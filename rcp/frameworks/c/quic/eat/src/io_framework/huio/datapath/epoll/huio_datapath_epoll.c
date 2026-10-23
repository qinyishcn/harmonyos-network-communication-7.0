/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "huio_datapath_epoll.h"

#include <fcntl.h>
#include <pthread.h>
#include <string.h>
#include <sys/eventfd.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <arpa/inet.h>
#include <net/if.h>
#include <securec.h>
#include <signal.h>
#include <netinet/udp.h>

#include "huio_scheduler_worker.h"
#include "huio_check_gso_support.h"

#define DEFAULT_CORE_MASK '4'
#define DEFAULT_IPTOS_ECN_MASK 0x03
#define DEFAULT_MAX_IFR_NUM 20
#define DEFAULT_SOCKET_RELEASED_TIME 5     // 默认等待5秒释放
#define DEFAULT_DATAPATH_RELEASED_TIME 60  // 默认等待60s释放
#define HUIO_US_PER_MS 1000
#define HUIO_US_PER_HALF_MS 500
#define HUIO_MAX_UDP_PAYLOAD_LENGTH (HUIO_DEFAULT_MAX_MTU - HUIO_UDP_HEADER_LEN - HUIO_IPV4_HEADER_LEN)

static uniform_datapath *g_epoll_dp;
static __thread uint32_t g_current_proc_index = UINT32_MAX;

static inline size_t huio_max_recv_udp_payload_length(void)
{
    if (g_epoll_dp->mtu > HUIO_MAX_UDP_PAYLOAD_LENGTH + HUIO_UDP_HEADER_LEN + HUIO_IPV4_HEADER_LEN) {
        return g_epoll_dp->mtu - (HUIO_UDP_HEADER_LEN + HUIO_IPV4_HEADER_LEN);
    }
    return HUIO_MAX_UDP_PAYLOAD_LENGTH;
}

static inline size_t huio_max_send_udp_payload_length(void)
{
    size_t mtu = g_epoll_dp->mtu;
    return mtu - (HUIO_UDP_HEADER_LEN + HUIO_IPV4_HEADER_LEN);
}

static inline int socket_context_set_events(uniform_socket_context *socket_ctx, int operation, uint32_t events)
{
    struct epoll_event sock_fd_ep_evt = {
        .events = events, .data = {.ptr = &socket_ctx->socket_events[SOCKET_EVENT_TYPE_SOCKET]}};

    return epoll_ctl(socket_ctx->proc_context->epoll_fd, operation, socket_ctx->socket_fd, &sock_fd_ep_evt);
}

static int set_socket_options_ipv4(int socket_fd, const uniform_addr *remote_addr)
{
    int status = CODE_SUCCESS;

    int option = RCVBUF_LENGTH;
    if (setsockopt(socket_fd, SOL_SOCKET, SO_RCVBUF, (const void *)&option, sizeof(option)) < 0) {
        status = errno;
        goto Exit;
    }
    option = IP_PMTUDISC_PROBE;
    if (setsockopt(socket_fd, IPPROTO_IP, IP_MTU_DISCOVER, (const void *)&option, sizeof(option)) < 0) {
        status = errno;
        goto Exit;
    }
    option = 1;
    if (setsockopt(socket_fd, IPPROTO_IP, IP_PKTINFO, (const void *)&option, sizeof(option)) < 0) {
        status = errno;
        goto Exit;
    }
    if (setsockopt(socket_fd, IPPROTO_IP, IP_RECVTOS, (const void *)&option, sizeof(option)) < 0) {
        status = errno;
        goto Exit;
    }

    if (remote_addr == NULL &&
        setsockopt(socket_fd, SOL_SOCKET, SO_REUSEPORT, (const void *)&option, sizeof(option)) < 0) {
        status = errno;
        goto Exit;
    }

Exit:
    return status;
}

static int set_socket_options_ipv6(int socket_fd, uniform_addr *remote_addr)
{
    int status = CODE_SUCCESS;

    int option = 0;
    if (setsockopt(socket_fd, IPPROTO_IPV6, IPV6_V6ONLY, (const void *)&option, sizeof(option)) < 0) {
        status = errno;
        goto Exit;
    }
    option = IP_PMTUDISC_PROBE;
    if (setsockopt(socket_fd, IPPROTO_IPV6, IPV6_MTU_DISCOVER, (const void *)&option, sizeof(option)) < 0) {
        status = errno;
        goto Exit;
    }
    option = 1;
    if (setsockopt(socket_fd, IPPROTO_IPV6, IPV6_DONTFRAG, (const void *)&option, sizeof(option)) < 0) {
        status = errno;
        goto Exit;
    }
    option = 1;
    if (setsockopt(socket_fd, IPPROTO_IPV6, IPV6_RECVPKTINFO, (const void *)&option, sizeof(option)) < 0) {
        status = errno;
        goto Exit;
    }
    option = 1;
    if (setsockopt(socket_fd, IPPROTO_IPV6, IPV6_RECVTCLASS, (const void *)&option, sizeof(option)) < 0) {
        status = errno;
        goto Exit;
    }

Exit:
    return status;
}

static int set_socket_options(int socket_fd, uniform_addr *remote_addr, bool is_ipv4)
{
    int status = CODE_SUCCESS;

    if (is_ipv4) {
        status = set_socket_options_ipv4(socket_fd, remote_addr);
    } else {
        status = set_socket_options_ipv6(socket_fd, remote_addr);
    }

    if (status != CODE_SUCCESS) {
        UNIFORM_IO_LOG_ERR("set sockopt failed: %s", strerror(errno));
    }
    return status;
}

static int init_clean_fd(uniform_socket_context *socket_ctx)
{
    int status = CODE_SUCCESS;
    // create event fd and clean fd
    socket_ctx->clean_fd = eventfd(0, EFD_CLOEXEC);
    if (socket_ctx->clean_fd == INVALID_FD) {
        status = errno;
        goto Exit;
    }

    // add fd to epoll_dp
    struct epoll_event clean_event = {
        .data = {.ptr = &socket_ctx->socket_events[SOCKET_EVENT_TYPE_CLEANUP]}, .events = EPOLLIN};
    if (epoll_ctl(socket_ctx->proc_context->epoll_fd, EPOLL_CTL_ADD, socket_ctx->clean_fd, &clean_event) != 0) {
        status = errno;
        goto Exit;
    }

Exit:
    if (status != CODE_SUCCESS) {
        UNIFORM_IO_LOG_ERR("init clean fd failed: %s", strerror(errno));
        (void)close(socket_ctx->clean_fd);
        socket_ctx->clean_fd = INVALID_FD;
    }
    return status;
}

static int GetLocalInfo(int fd, const uniform_addr *local_addr, char *name, uint32_t len)
{
    struct ifreq ifr[DEFAULT_MAX_IFR_NUM];
    struct ifconf ifc;

    ifc.ifc_len = sizeof(ifr);
    ifc.ifc_buf = (caddr_t)ifr;
    if (ioctl(fd, SIOCGIFCONF, (char *)&ifc) == 0) {
        uint32_t num = (uint32_t)(ifc.ifc_len / sizeof(struct ifreq));
        for (uint32_t i = 0; i < num && i < DEFAULT_MAX_IFR_NUM; i++) {
            if (ioctl(fd, SIOCGIFADDR, (char *)&ifr[i]) != 0) {
                continue;
            }
            if (((struct sockaddr_in *)&(ifr[i].ifr_addr))->sin_addr.s_addr == local_addr->ipv4.sin_addr.s_addr) {
                (void)strcpy_s(name, len, ifr[i].ifr_name);
                UNIFORM_IO_LOG_INFO("GetLocalInfo get name: %s\n", name);
                return CODE_SUCCESS;
            }
        }
    }
    return CODE_INTERNAL_ERROR;
}

static int init_socket_context(
    uniform_socket_context *socket_ctx, uniform_addr *local_addr, uniform_addr *remote_addr, bool is_ipv4)
{
    int status = CODE_SUCCESS;
    // create socket fd

    socket_ctx->socket_fd = socket(is_ipv4 ? AF_INET : AF_INET6, SOCK_DGRAM | SOCK_NONBLOCK, IPPROTO_UDP);
    if (socket_ctx->socket_fd == INVALID_FD) {
        status = errno;
        goto Exit;
    }

    // event register in epoll_dp, 0 for cleanup, 1 for socket
    for (uint32_t event_num = 0; event_num < ARRAYSIZE(socket_ctx->socket_events); ++event_num) {
        socket_ctx->socket_events[event_num] = (uint8_t)event_num;
    }

    // Initialize clean_fd
    status = init_clean_fd(socket_ctx);
    if (status != CODE_SUCCESS) {
        goto Exit;
    }

    // set sock options
    status = set_socket_options(socket_ctx->socket_fd, remote_addr, is_ipv4);
    if (status != CODE_SUCCESS) {
        goto Exit;
    }

    // connect remote address
    if (remote_addr != NULL) {
        if (local_addr != NULL && is_ipv4) {
            char dev[DEFAULT_MAX_IFR_NUM] = {0};
            // bind local address
            status = GetLocalInfo(socket_ctx->socket_fd, local_addr, &dev[0], DEFAULT_MAX_IFR_NUM);
            if (status != CODE_SUCCESS) {
                UNIFORM_IO_LOG_ERR("GetLocalInfo failed, error code %d", (int)status);
                goto Exit;
            }
            if (setsockopt(socket_ctx->socket_fd, SOL_SOCKET, SO_BINDTODEVICE, dev, (unsigned int)(strlen(dev) + 1)) ==
                -1) {
                status = errno;
                UNIFORM_IO_LOG_ERR("setsockopt(SO_BINDTODEVICE) failed, error code %d", (int)errno);
                goto Exit;
            }
        }
        if (is_ipv4) {
            if ((status = connect(socket_ctx->socket_fd, &remote_addr->ip, sizeof(remote_addr->ip))) < 0) {
                goto Exit;
            }
            uniform_addr *s_local_addr = &socket_ctx->socket->local_addr;
            socklen_t length = (socklen_t)sizeof(s_local_addr->ip);
            if ((status = getsockname(socket_ctx->socket_fd, &s_local_addr->ip, &length)) < 0) {
                goto Exit;
            }
        } else {
            if ((status = connect(socket_ctx->socket_fd, (struct sockaddr *)&remote_addr->ipv6,
                sizeof(remote_addr->ipv6))) < 0) {
                goto Exit;
            }
            uniform_addr *s_local_addr = &socket_ctx->socket->local_addr;
            socklen_t length = (socklen_t)sizeof(s_local_addr->ipv6);
            if ((status = getsockname(socket_ctx->socket_fd, (struct sockaddr *)&s_local_addr->ipv6, &length)) < 0) {
                goto Exit;
            }
        }
    } else {
        // bind local address
        if (is_ipv4) {
            if (local_addr != NULL &&
                bind(socket_ctx->socket_fd, &local_addr->ip, ((socklen_t)sizeof(local_addr->ip))) < 0) {
                status = errno;
                goto Exit;
            }
        } else {
            if (local_addr != NULL && bind(socket_ctx->socket_fd, (struct sockaddr *)&local_addr->ipv6,
                ((socklen_t)sizeof(local_addr->ipv6))) < 0) {
                status = errno;
                goto Exit;
            }
        }
    }
    // add fd to epoll_dp
    struct epoll_event socket_event = {
        .data = {.ptr = &socket_ctx->socket_events[SOCKET_EVENT_TYPE_SOCKET]}, .events = EPOLLIN};
    if (epoll_ctl(socket_ctx->proc_context->epoll_fd, EPOLL_CTL_ADD, socket_ctx->socket_fd, &socket_event) != 0) {
        status = errno;
        goto Exit;
    }

Exit:
    if (status != CODE_SUCCESS) {
        UNIFORM_IO_LOG_ERR("init socket context failed: %s,", strerror(errno));
        (void)close(socket_ctx->socket_fd);
        socket_ctx->socket_fd = INVALID_FD;
    }
    return status;
}

static void free_send_data_buffer(uniform_proc_context *proc_context, uniform_buffer *buffer)
{
    if (buffer->buffer_ptr != NULL) {
        uniform_memory_pool_free(&proc_context->send_buffer_data_pool, buffer->buffer_ptr);
        buffer->buffer_ptr = NULL;
    }
    uniform_memory_pool_free(&proc_context->send_buffer_pool, buffer);
}

static void free_send_data(uniform_send_data *send_data)
{
    if (send_data == NULL) {
        return;
    }

    if (send_data->proc_context == NULL) {
        UNIFORM_IO_LOG_ERR("error code:%d, free send data failed", CODE_PARAM_ERROR);
        return;
    }

    uniform_proc_context *proc_ctx = send_data->proc_context;
    for (uint32_t i = 0; i < send_data->buffer_count; i++) {
        free_send_data_buffer(proc_ctx, send_data->buffers[i]);
        send_data->buffers[i] = NULL;
    }
    uniform_memory_pool_free(&proc_ctx->send_data_pool, send_data);
}

static void uninit_full_socket_context(uniform_socket_context *socket_context)
{
    if (socket_context->clean_fd == INVALID_FD) {
        return;
    }

    int epoll_fd = socket_context->proc_context->epoll_fd;
    (void)epoll_ctl(epoll_fd, EPOLL_CTL_DEL, socket_context->clean_fd, NULL);
    (void)close(socket_context->clean_fd);
    socket_context->clean_fd = INVALID_FD;
    (void)close(socket_context->socket_fd);
    socket_context->socket_fd = INVALID_FD;

    for (ssize_t i = 0; i < MAX_RECV_BATCH_SIZE; i++) {
        if (socket_context->recv_blocks[i] != NULL) {
            uniform_recv_data *recv_data_chain = &socket_context->recv_blocks[i]->packet;
            uniform_recv_data *datagram;
            while ((datagram = recv_data_chain) != NULL) {
                recv_data_chain = recv_data_chain->next;
                uniform_recv_block *recv_block = HUIO_CONTAINER_OF(datagram, uniform_recv_block, packet);
                if (recv_block->owner != NULL) {
                    uniform_memory_pool_free(recv_block->owner, recv_block);
                }
            }
        }
    }

    while (!uniform_is_list_empty(&socket_context->pending_send_data)) {
        bidirect_list_entry *entry = uniform_list_remove_head(&socket_context->pending_send_data);
        free_send_data(HUIO_CONTAINER_OF(entry, uniform_send_data, data_link));
        socket_context->pending_send_data_len--;
    }

    uniform_release_stop_reference(&socket_context->socket->socket_stop_event);
}

static void uninit_socket_unfinished_context(uniform_socket_context *socket_context)
{
    // Uninitialized socket context
    int epoll_fd = socket_context->proc_context->epoll_fd;
    if (socket_context->clean_fd != CODE_INTERNAL_ERROR) {
        (void)epoll_ctl(epoll_fd, EPOLL_CTL_DEL, socket_context->clean_fd, NULL);
        (void)close(socket_context->clean_fd);
        socket_context->clean_fd = INVALID_FD;
    }
    if (socket_context->socket_fd != CODE_INTERNAL_ERROR) {
        (void)epoll_ctl(epoll_fd, EPOLL_CTL_DEL, socket_context->socket_fd, NULL);
        (void)close(socket_context->socket_fd);
        socket_context->socket_fd = INVALID_FD;
    }

    uniform_release_stop_reference(&socket_context->socket->socket_stop_event);
}

static void uninit_socket_context(uniform_socket_context *socket_context)
{
    (void)epoll_ctl(socket_context->proc_context->epoll_fd, EPOLL_CTL_DEL, socket_context->socket_fd, NULL);

    if ((g_epoll_dp->own_thread) && (get_thread_id() != socket_context->proc_context->thread_id)) {
        const eventfd_t value = 1;
        (void)eventfd_write(socket_context->clean_fd, value);
    } else {
        uninit_full_socket_context(socket_context);
    }
}

static inline uniform_recv_block *alloc_recv_block(uniform_proc_context *proc_ctx)
{
    uniform_recv_block *block = uniform_memory_pool_alloc(&proc_ctx->recv_block_pool);
    if (block == NULL) {
        UNIFORM_IO_LOG_ERR("alloc recv block failed: %s", strerror(errno));
    } else {
        block->owner = &proc_ctx->recv_block_pool;
        block->packet.data = block->payload;
        block->packet.next = NULL;
        block->packet.data_length = 0;
    }
    return block;
}

static int prepare_socket_recv(uniform_socket_context *socket_ctx)
{
    // Allocate space for next recv
    for (int i = 0; i < MAX_RECV_BATCH_SIZE; i++) {
        // Fill in the information required for sending cyclically.
        if (socket_ctx->recv_blocks[i] == NULL) {
            socket_ctx->recv_blocks[i] = alloc_recv_block(socket_ctx->proc_context);
            if (socket_ctx->recv_blocks[i] == NULL) {
                UNIFORM_IO_LOG_ERR("Failed to initialize the recv block.");
                return CODE_OUT_OF_MEMORY;
            }
        }
        uniform_recv_block *block = socket_ctx->recv_blocks[i];
        socket_ctx->recv_iov[i].iov_base = block->payload;
        socket_ctx->recv_iov[i].iov_len = huio_max_recv_udp_payload_length();

        struct msghdr *msgh = &socket_ctx->recv_msg_header[i].msg_hdr;
        msgh->msg_iov = &socket_ctx->recv_iov[i];
        msgh->msg_iovlen = 1;
        msgh->msg_name = &block->packet.addr_info.remote_addr;
        msgh->msg_namelen = sizeof(block->packet.addr_info.remote_addr);
        msgh->msg_control = &socket_ctx->recv_msg_control[i].data[0];
        msgh->msg_controllen = sizeof(socket_ctx->recv_msg_control[i].data);
    }
    return CODE_SUCCESS;
}

static uniform_proc_context *get_proc_context_for_socket(const uniform_socket *socket, uint32_t proc_context_index)
{
    // datapath proc is drove by user
    if ((!g_epoll_dp->own_thread) && (g_current_proc_index != UINT32_MAX)) {
        return &g_epoll_dp->proc_contexts[g_current_proc_index];
    }

    // Proc_context of server socket_contexts corresponds to proc_contexts of epoll_dp.
    // Proc_context[0] of client socket_contexts corresponds to proc_contexts[Actual core ID] of epoll_dp.
    return &g_epoll_dp->proc_contexts[proc_context_index % g_epoll_dp->proc_config->proc_number];
}

static uint32_t get_proc_idx(int worker_idx, bool is_server, uint32_t loop_idx)
{
    // rtc mode use eat worker idx to map proc index
    if (worker_idx > 0) {
        return (uint32_t)(worker_idx - 1);
    }
    // pipeline mode server create socket on each proc
    if (is_server) {
        return loop_idx;
    }
    // pipeline mode client create socket on proc of eat worker core
    return get_current_proc();
}

static int init_single_socket(uniform_socket *socket, uniform_udp_config *config, uint32_t i,
    uint32_t *success_socket_recv_num, uint32_t *success_socket_lock_init_num)
{
    uniform_socket_context *socket_ctx = &socket->socket_contexts[i];
    socket_ctx->socket = socket;
    socket_ctx->socket_fd = INVALID_FD;
    socket_ctx->clean_fd = INVALID_FD;
    socket_ctx->proc_context =
        get_proc_context_for_socket(socket, get_proc_idx(config->worker_idx, socket->is_server, i));

    for (ssize_t recv_iov_num = 0; recv_iov_num < MAX_RECV_BATCH_SIZE; recv_iov_num++) {
        socket_ctx->recv_iov[recv_iov_num].iov_len = huio_max_recv_udp_payload_length();
    }
    bidirect_list_init(&socket_ctx->pending_send_data);
    socket_ctx->pending_send_data_len = 0;
    UNIFORM_LOCK_INIT(&socket_ctx->pending_send_lock, !g_epoll_dp->own_thread);
    uniform_add_stop_reference(&socket->socket_stop_event);
    *success_socket_lock_init_num = i;

    bool is_ipv4 = true;
    if (socket->is_server == 1) {
        is_ipv4 = socket->local_addr.ip.sa_family == AF_INET;
    } else {
        is_ipv4 = socket->remote_addr.ip.sa_family == AF_INET;
    }
    int status = init_socket_context(&socket->socket_contexts[i], config->local_addr, config->remote_addr, is_ipv4);
    if (status != CODE_SUCCESS) {
        *success_socket_recv_num = i;
        UNIFORM_IO_LOG_ERR("init socket context false");
        uninit_socket_unfinished_context(&socket->socket_contexts[i]);
        return status;
    }

    status = prepare_socket_recv(&socket->socket_contexts[i]);
    if (status != CODE_SUCCESS) {
        UNIFORM_IO_LOG_ERR("prepare socket recv false");
        *success_socket_recv_num = i;
        uninit_full_socket_context(&socket->socket_contexts[i]);
    }
    return status;
}

static int init_socket(uint32_t proc_count, uniform_socket *socket, uniform_udp_config *config)
{
    if (socket == NULL || config == NULL) {
        return INVALID_FD;
    }

    int status = CODE_SUCCESS;
    uint32_t success_socket_recv_num = 0;
    uint32_t success_socket_lock_init_num = 0;
    uniform_init_stop_event(&socket->socket_stop_event);
    uniform_add_stop_reference(&g_epoll_dp->datapath_stop_event);

    socket->contexts_count = proc_count;
    for (uint32_t i = 0; i < proc_count; i++) {
        status = init_single_socket(socket, config, i, &success_socket_recv_num, &success_socket_lock_init_num);
        if (status != CODE_SUCCESS) {
            goto Exit;
        }
    }

    if (config->local_addr == NULL) {
        size_t uniform_addr_len = sizeof(uniform_addr);
        config->local_addr = (uniform_addr *)uniform_alloc(uniform_addr_len);
        if (config->local_addr == NULL) {
            status = CODE_OUT_OF_MEMORY;
            goto Exit;
        }
        (void)memcpy_s(config->local_addr, uniform_addr_len, &socket->local_addr, uniform_addr_len);
    }

Exit:
    if (status != CODE_SUCCESS) {
        UNIFORM_IO_LOG_ERR("socket context init false");
        // uninit
        for (uint32_t current_socket = 0; current_socket < success_socket_recv_num; current_socket++) {
            // Completed the entire process. Cleanup is triggered or proactively cleared through clean_fd.
            uninit_full_socket_context(&socket->socket_contexts[current_socket]);
        }
        uniform_wait_stop_event(&socket->socket_stop_event, DEFAULT_SOCKET_RELEASED_TIME);
        uniform_release_stop_reference(&g_epoll_dp->datapath_stop_event);
        uniform_uninit_stop_event(&socket->socket_stop_event);
        for (uint32_t i = 0; i < success_socket_lock_init_num; i++) {
            UNIFORM_LOCK_UNINIT(&socket->socket_contexts[i].pending_send_lock);
        }
    }
    return status;
}

static int parse_socket_config(uniform_socket *socket, uniform_udp_config *config)
{
    DEBUG_ASSERT(socket != NULL && config != NULL);
    if (config->context_size > 0) {
        socket->copy_client_ctx = true;
        socket->client_context = uniform_alloc(config->context_size);
        if (socket->client_context == NULL) {
            return CODE_OUT_OF_MEMORY;
        }
        (void)memcpy_s(socket->client_context, config->context_size, config->callback_context, config->context_size);
    } else {
        socket->copy_client_ctx = false;
        socket->client_context = config->callback_context;
    }

    (void)memcpy_s(&socket->callbacks, sizeof(udp_callbacks), &config->callbacks, sizeof(udp_callbacks));

    if (config->local_addr != NULL) {
        (void)memcpy_s(&socket->local_addr, sizeof(uniform_addr), config->local_addr, sizeof(uniform_addr));
    }
    if (config->remote_addr != NULL) {
        (void)memcpy_s(&socket->remote_addr, sizeof(uniform_addr), config->remote_addr, sizeof(uniform_addr));
    }

    return CODE_SUCCESS;
}

static inline bool is_addr_unspecified(const uniform_addr *addr)
{
    return (addr->ip.sa_family == AF_INET && addr->ipv4.sin_addr.s_addr == INADDR_ANY) ||
           (addr->ip.sa_family == AF_INET6 && IN6_IS_ADDR_UNSPECIFIED(&addr->ipv6.sin6_addr));
}

/*******************************************************************************
  函 数 名		:  create_udp_socket
  功能描述		:  创建epoll使用的统一udp socket
  输入参数		:  config socket配置
  返 回 值		:  uniform_socket* 返回通用socket地址
*******************************************************************************/
void *create_udp_socket_epoll(uniform_udp_config *config)
{
    if (g_epoll_dp == NULL || config == NULL) {
        UNIFORM_IO_LOG_ERR("error code:%d, create udp socket fail", CODE_PARAM_ERROR);
        return NULL;
    }

    bool is_server = config->remote_addr == NULL;
    if (is_server && config->local_addr == NULL) {
        UNIFORM_IO_LOG_ERR("error code:%d, create udp socket fail", CODE_OUT_OF_MEMORY);
        return NULL;
    }
    if (is_server && is_addr_unspecified(config->local_addr)) {
        UNIFORM_IO_LOG_ERR("error code:%d, create udp socket fail", CODE_PARAM_ERROR);
        return NULL;
    }
    if ((!g_epoll_dp->own_thread) && (g_current_proc_index == UINT32_MAX)) {
        UNIFORM_IO_LOG_ERR("create udp socket failed, get_proc_context_of_current_core_epoll MUST has been called "
                           "before this function, and this function MUST be called in same thread as "
                           "get_proc_context_of_current_core_epoll");
        return NULL;
    }
    int status = CODE_SUCCESS;
    uint32_t proc_count = g_epoll_dp->proc_config->proc_number;
    if ((!g_epoll_dp->own_thread) || !is_server || config->worker_idx >= 0) {
        proc_count = 1;
    }

    size_t socket_length = sizeof(uniform_socket) + proc_count * sizeof(uniform_socket_context);
    uniform_socket *socket = (uniform_socket *)uniform_alloc(socket_length);
    if (socket == NULL) {
        status = CODE_OUT_OF_MEMORY;
        goto Exit;
    }

    int ret = memset_s(socket, socket_length, 0, socket_length);
    if (ret < 0) {
        status = CODE_OUT_OF_MEMORY;
        goto Exit;
    }

    socket->is_server = is_server;
    socket->is_child = false;
    socket->base_socket = NULL;
    socket->server_socket_context = NULL;
    if ((status = parse_socket_config(socket, config)) != CODE_SUCCESS) {
        goto Exit;
    }

    if ((status = init_socket(proc_count, socket, config)) != CODE_SUCCESS) {
        goto Exit;
    }

    atomic_init(&socket->ref_count, 0);
Exit:
    if (status && socket != NULL) {
        if (socket->client_context != NULL && socket->copy_client_ctx) {
            uniform_free(socket->client_context);
        }
        uniform_free(socket);
        socket = NULL;
        UNIFORM_IO_LOG_ERR("error code:%d, create udp socket fail", status);
    }
    return (void *)socket;
}

static int pending_data_processing(uniform_socket_context *socket_ctx, bool *send_pending, uniform_send_data *send_data)
{
    int status = CODE_SUCCESS;
    // data processing to be sent
    for (size_t i = 0; i < send_data->buffer_count; ++i) {
        send_data->iovs[i * NUM_IOVEC_PER_PACKET].iov_base = send_data->buffers[i]->buffer_ptr;
        send_data->iovs[i * NUM_IOVEC_PER_PACKET].iov_len = send_data->buffers[i]->length;
    }

    // Check to see if we need to pend.
    UNIFORM_LOCK_ACQUIRE(&socket_ctx->pending_send_lock);
    if (!uniform_is_list_empty(&socket_ctx->pending_send_data)) {
        if (socket_ctx->pending_send_data_len < MEMORY_PEDING_SEND_DATA_LEN_MAX) {
            bidirect_list_insert_end(&socket_ctx->pending_send_data, &send_data->data_link);
            socket_ctx->pending_send_data_len++;
            status = CODE_SEND_PENDING;
            send_data->is_pending = true;
        } else {
            status = CODE_SEND_PENDING_EXCEED_MAX;
        }
        *send_pending = true;
    }
    UNIFORM_LOCK_RELEASE(&socket_ctx->pending_send_lock);
    return status;
}

static void gso_msghdr_init(struct gso_config_param *gso_conf, struct sockaddr *ip, size_t len)
{
    if (!is_gso_support()) {
        return;
    }
    (void)memset_s(gso_conf, sizeof(struct gso_config_param), 0, sizeof(struct gso_config_param));
    gso_conf->gso_mhdr.msg_name = ip;
    gso_conf->gso_mhdr.msg_namelen = (uint32_t)len;
    gso_conf->gso_mhdr.msg_iov = gso_conf->gso_iovs;
    gso_conf->gso_mhdr.msg_iovlen = 0;
    gso_conf->gso_mhdr.msg_control = gso_conf->gso_msg_control;
    gso_conf->gso_mhdr.msg_controllen = 0;
    gso_conf->gso_mhdr.msg_flags = 0;
}

static void gso_msghdr_set(
    struct gso_config_param *gso_conf, struct iovec *iov, struct cmsghdr *c_msg_data, uint8_t ecn)
{
    gso_conf->gso_iovs[gso_conf->gso_mhdr.msg_iovlen].iov_base = iov->iov_base;
    gso_conf->gso_iovs[gso_conf->gso_mhdr.msg_iovlen].iov_len = iov->iov_len;
    gso_conf->gso_mhdr.msg_iovlen++;

    struct cmsghdr *c_msg = NULL;
    if (gso_conf->gso_mhdr.msg_iovlen == 1) {
        gso_conf->gso_mhdr.msg_controllen = CMSG_SPACE(sizeof(int));
        c_msg = CMSG_FIRSTHDR(&gso_conf->gso_mhdr);
        (void)memcpy_s(CMSG_DATA(c_msg), sizeof(uint8_t), &ecn, sizeof(uint8_t));
        c_msg->cmsg_level = c_msg_data->cmsg_level;
        c_msg->cmsg_type = c_msg_data->cmsg_type;
        c_msg->cmsg_len = c_msg_data->cmsg_len;
    } else if (gso_conf->gso_mhdr.msg_iovlen > 1 && gso_conf->gso_mhdr.msg_controllen == CMSG_SPACE(sizeof(int))) {
        // if data pkt length <= huio_max_udp_payload_length(), set GSO will lead to checksum problem
        gso_conf->gso_mhdr.msg_controllen += CMSG_SPACE(sizeof(uint16_t));
        c_msg = CMSG_NXTHDR(&gso_conf->gso_mhdr, CMSG_FIRSTHDR(&gso_conf->gso_mhdr));
        if (c_msg == NULL) {
            UNIFORM_IO_LOG_ERR("CMSG HDR is null\n");
            return;
        }
        c_msg->cmsg_level = SOL_UDP;
        c_msg->cmsg_type = UDP_SEGMENT;
        c_msg->cmsg_len = CMSG_LEN(sizeof(uint16_t));
        uint16_t *valp = (uint16_t *)(void *)CMSG_DATA(c_msg);
        *valp = (uint16_t)huio_max_send_udp_payload_length();
    }
}

uint8_t build_mhdrs(const uniform_socket *socket, uniform_send_data *send_data, struct mmsghdr *mhdrs)
{
    uint8_t mhdrs_idx = 0;
    struct cmsghdr c_msg;
    (void)memset_s(&c_msg, sizeof(c_msg), 0, sizeof(c_msg));
    uniform_addr *remote_addr = &send_data->remote_addr;
    (void)memset_s(send_data->control_buffer[send_data->sent_buffer_count],
        (MAX_SEND_BATCH_SIZE - send_data->sent_buffer_count) * MAX_CONTROL_BUFFER_SIZE, 0,
        (send_data->buffer_count - send_data->sent_buffer_count) * MAX_CONTROL_BUFFER_SIZE);

    struct sockaddr *ip =
        socket->remote_addr.ip.sa_family == AF_INET ? &remote_addr->ip : (struct sockaddr *)&remote_addr->ipv6;
    size_t len = socket->remote_addr.ip.sa_family == AF_INET ? sizeof(remote_addr->ip) : sizeof(remote_addr->ipv6);

    c_msg.cmsg_level = socket->remote_addr.ip.sa_family == AF_INET ? IPPROTO_IP : IPPROTO_IPV6;
    c_msg.cmsg_type = socket->remote_addr.ip.sa_family == AF_INET ? IP_TOS : IPV6_TCLASS;
    c_msg.cmsg_len = CMSG_LEN(sizeof(int));

    gso_msghdr_init(&send_data->gso_conf, ip, len);

    for (uint32_t i = send_data->sent_buffer_count; i < send_data->buffer_count; i++) {
        if (is_gso_support() &&
            send_data->iovs[i * NUM_IOVEC_PER_PACKET].iov_len >= huio_max_send_udp_payload_length()) {
            gso_msghdr_set(&send_data->gso_conf, &send_data->iovs[i * NUM_IOVEC_PER_PACKET], &c_msg, send_data->ecn[i]);
            continue;
        }

        // Filling in messages cyclically
        struct msghdr temp_mhdr = {.msg_name = ip,
            .msg_namelen = len,
            .msg_iov = &send_data->iovs[i * NUM_IOVEC_PER_PACKET],
            .msg_iovlen = 1,
            .msg_control = send_data->control_buffer[i],
            .msg_controllen = CMSG_SPACE(sizeof(int)),
            .msg_flags = 0};

        mhdrs[mhdrs_idx].msg_hdr = temp_mhdr;
        mhdrs[mhdrs_idx].msg_len = 0;
        struct msghdr *mhdr = &mhdrs[mhdrs_idx].msg_hdr;

        struct cmsghdr *c_msg_ctrl = CMSG_FIRSTHDR(mhdr);
        (void)memcpy_s(CMSG_DATA(c_msg_ctrl), sizeof(uint8_t), &send_data->ecn[i], sizeof(uint8_t));
        c_msg_ctrl->cmsg_level = c_msg.cmsg_level;
        c_msg_ctrl->cmsg_type = c_msg.cmsg_type;
        c_msg_ctrl->cmsg_len = c_msg.cmsg_len;
        mhdrs_idx++;
    }

    if (is_gso_support() && send_data->gso_conf.gso_mhdr.msg_iovlen > 0) {
        mhdrs[mhdrs_idx].msg_hdr = send_data->gso_conf.gso_mhdr;
        mhdrs[mhdrs_idx].msg_len = 0;
        mhdrs_idx++;
    }
    return mhdrs_idx;
}

static bool is_network_error(int status)
{
    return status == ECONNREFUSED || status == EHOSTUNREACH || status == ENETUNREACH;
}

static int process_send_error(
    bool is_pending_data, uniform_socket_context *socket_ctx, uniform_send_data *send_data, bool *send_pending)
{
    if (errno == EAGAIN || errno == EWOULDBLOCK || (is_gso_support() && errno == EIO)) {
        if (is_gso_support() && errno == EIO) {
            /* EIO may be caused by netdevices not support checksum offload, so kernel gso return EIO.
             * As kernel udp gso suggested, fallback to send.
             */
            turn_gso_down();
        }
        int status = CODE_SEND_PENDING;
        if (!is_pending_data) {
            UNIFORM_LOCK_ACQUIRE(&socket_ctx->pending_send_lock);
            if (socket_ctx->pending_send_data_len < MEMORY_PEDING_SEND_DATA_LEN_MAX) {
                bidirect_list_insert_end(&socket_ctx->pending_send_data, &send_data->data_link);
                socket_ctx->pending_send_data_len++;
                send_data->is_pending = true;
            } else {
                status = CODE_SEND_PENDING_EXCEED_MAX;
            }
            UNIFORM_LOCK_RELEASE(&socket_ctx->pending_send_lock);
        }
        *send_pending = true;

        int ret = socket_context_set_events(socket_ctx, EPOLL_CTL_MOD, EPOLLIN | EPOLLOUT);
        if (ret != 0) {
            UNIFORM_IO_LOG_ERR("error code:%u, epoll_dp ctl failed", errno);
            return errno;
        }
        return status;
    } else {
        UNIFORM_IO_LOG_ERR("error code:%u, send mmsg failed", errno);
        if (is_network_error(errno)) {
            socket_ctx->socket->callbacks.send_err_callback(
                socket_ctx->socket->client_context, &send_data->remote_addr);
        }
        return errno;
    }
}

/*******************************************************************************
  函 数 名		:  do_socket_send
  功能描述		:  执行发送
  返 回 值		:  status错误码：
  CODE_SUCCESS: 成功发送，释放send_data
  CODE_SEND_PENDING: 等待pending发送，不释放send_data
  CODE_SEND_PENDING_EXCEED_MAX: pending列表过长，无法pending发送，由外部释放send_data
  CODE_PARAM_ERROR: 参数错误，由外部释放send_data
*******************************************************************************/
static int do_socket_send(uniform_socket *socket, uniform_send_data *send_data, bool is_pending_data)
{
    // Socket Released
    int status = CODE_SUCCESS;
    bool send_pending = false;

    if (g_epoll_dp->proc_config->proc_number == 0) {
        return CODE_PARAM_ERROR;
    }

    uint32_t curr_proc = 0;
    if (g_epoll_dp->own_thread) {
        curr_proc = socket->is_server ? (get_current_proc() % socket->contexts_count) : 0;
    }
    uniform_socket_context *socket_ctx =
        socket->is_child ? socket->server_socket_context : &socket->socket_contexts[curr_proc];

    if (!is_pending_data) {
        status = pending_data_processing(socket_ctx, &send_pending, send_data);
        if (status != CODE_SUCCESS) {
            goto Exit;
        }
    }

    struct mmsghdr mhdrs[MAX_SEND_BATCH_SIZE];
    uint32_t gso_mhdrs_len = build_mhdrs(socket, send_data, mhdrs);
    uint32_t gso_send_len = 0;
    uint32_t *mhdrs_len = &gso_mhdrs_len;
    uint32_t *send_len = &gso_send_len;
    while (*send_len < *mhdrs_len) {
        // Send messages in sequence
        int successfully_sent_messages =
            sendmmsg(socket_ctx->socket_fd, &mhdrs[*send_len], (*mhdrs_len - *send_len), 0);

        DEBUG_ASSERT(successfully_sent_messages != 0);
        if (successfully_sent_messages < 0) {
            status = process_send_error(is_pending_data, socket_ctx, send_data, &send_pending);
            goto Exit;
        } else {
            *send_len += (uint32_t)successfully_sent_messages;
            send_data->sent_buffer_count += (uint32_t)successfully_sent_messages;
        }
    }
    status = CODE_SUCCESS;

    if (is_pending_data) {
        int ret = socket_context_set_events(socket_ctx, EPOLL_CTL_MOD, EPOLLIN);
        if (ret != 0) {
            UNIFORM_IO_LOG_WARN("error code:%u, epoll_dp ctl mod for EPOLLIN failed", errno);
        }
    }

Exit:
    if (!send_pending && !is_pending_data) {
        // Add TCP when necessary
        if (status != CODE_SUCCESS) {
            UNIFORM_IO_LOG_ERR("error code:%lu, sendmmsg completion", status);
        } else {
            free_send_data(send_data);
            send_data = NULL;
        }
    }
    return status;
}

void free_recv_blocks(uniform_recv_data *parse_data)
{
    uniform_recv_data *curr;
    while ((curr = parse_data) != NULL) {
        parse_data = curr->next;
        free_recv_pkt_epoll(curr);
    }
}

void process_recv_msg(uniform_socket_context *socket_ctx, int msg_num)
{
    // Resolve the source address from recv_blocks and call the udp callback to process pkts.
    DEBUG_ASSERT(msg_num <= MAX_RECV_BATCH_SIZE);
    uniform_recv_data *recv_head = NULL;
    uniform_recv_data *recv_tail = NULL;
    uint32_t recv_bytes = 0;

    for (int i = 0; i < msg_num; i++) {
        // recv_block has been assigned to recv_msg_header's iov_base in prepare_socket_recv
        uniform_recv_block *curr_block = socket_ctx->recv_blocks[i];
        uniform_recv_data *recv_pkt = &curr_block->packet;

        for (struct cmsghdr *cmsg = CMSG_FIRSTHDR(&socket_ctx->recv_msg_header[i].msg_hdr); cmsg != NULL;
             cmsg = CMSG_NXTHDR(&socket_ctx->recv_msg_header[i].msg_hdr, cmsg)) {
            if ((cmsg->cmsg_level == IPPROTO_IP) && (cmsg->cmsg_type == IP_TOS) && (cmsg->cmsg_len)) {
                recv_pkt->ecn = *((uint8_t *)CMSG_DATA(cmsg)) & DEFAULT_IPTOS_ECN_MASK;
            }
        }

        socket_ctx->recv_blocks[i] = NULL;
        recv_pkt->next = NULL;
        if (recv_head == NULL) {
            recv_head = recv_pkt;
            recv_tail = recv_head;
        } else {
            recv_tail->next = recv_pkt;
            recv_tail = recv_tail->next;
        }

        recv_pkt->data_length = (uint16_t)socket_ctx->recv_msg_header[i].msg_len;
        recv_bytes += recv_pkt->data_length;
    }

    if (recv_bytes > 0) {
        socket_ctx->socket->callbacks.recv_callback(socket_ctx->socket->client_context, recv_head);
    } else {
        free_recv_blocks(recv_head);
    }

    // prepare for next recv
    int res = prepare_socket_recv(socket_ctx);
    if (res != 0) {
        UNIFORM_IO_LOG_ERR("error code:%d, prepare receive failed", res);
    }
}

static void free_send_buffer_after_socket_freed(uniform_buffer *buffer)
{
    uniform_free(buffer->buffer_ptr);
    uniform_free(buffer);
}

/*******************************************************************************
  函 数 名		:  free_send_buffer
  功能描述		:  释放send_data中的buffer
  输入参数		:  socket socket
  输入参数		:  buffer 单个发送数据指针
  返 回 值		:  None
*******************************************************************************/
void free_send_buffer_epoll(void *socket, uniform_buffer *buffer)
{
    uniform_socket *socket_in = (uniform_socket *)socket;
    if (socket_in == NULL || socket_in->curr_send_data == NULL) {
        free_send_buffer_after_socket_freed(buffer);
        UNIFORM_IO_LOG_WARN("free failed, buffer not allocated from io");
        return;
    }
    if (g_epoll_dp == NULL) {
        return;
    }
    uniform_send_data *send_data = socket_in->curr_send_data;
    if (send_data->proc_context == NULL) {
        UNIFORM_IO_LOG_WARN("free failed, proc_context is empty");
        return;
    }
    free_send_data_buffer(send_data->proc_context, buffer);
}

static void free_pending_data(uniform_socket_context *socket_ctx, uniform_send_data **send_data)
{
    UNIFORM_LOCK_ACQUIRE(&socket_ctx->pending_send_lock);
    if (!bidirect_list_is_empty(&socket_ctx->pending_send_data)) {
        (void)bidirect_list_pop_pront(&socket_ctx->pending_send_data);
        socket_ctx->pending_send_data_len--;
        free_send_data(*send_data);
    }
    UNIFORM_LOCK_RELEASE(&socket_ctx->pending_send_lock);
    *send_data = NULL;
}

static int send_pending_data_msg(uniform_socket_context *socket_ctx)
{
    int status = CODE_SUCCESS;
    uniform_send_data *send_data = NULL;

    // Send data
    while (status == CODE_SUCCESS) {
        UNIFORM_LOCK_ACQUIRE(&socket_ctx->pending_send_lock);
        if (!bidirect_list_is_empty(&socket_ctx->pending_send_data)) {
            send_data = HUIO_CONTAINER_OF(socket_ctx->pending_send_data.next, uniform_send_data, data_link);
        } else {
            // Exit without data.
            UNIFORM_LOCK_RELEASE(&socket_ctx->pending_send_lock);
            break;
        }
        UNIFORM_LOCK_RELEASE(&socket_ctx->pending_send_lock);

        if (send_data != NULL) {
            status = do_socket_send(socket_ctx->socket, send_data, true);
            if (status != CODE_SEND_PENDING) {
                free_pending_data(socket_ctx, &send_data);
            }
        }
    }
    return status;
}

static void network_err_callback(int err_num, uniform_socket_context *socket_ctx)
{
    if (!is_network_error(err_num)) {
        return;
    }

    if (socket_ctx->socket->callbacks.send_err_callback == NULL || socket_ctx->socket->client_context == NULL) {
        UNIFORM_IO_LOG_WARN("err_callback == NULL || client_context == NULL");
        return;
    }

    socket_ctx->socket->callbacks.send_err_callback(
        socket_ctx->socket->client_context, &socket_ctx->socket->remote_addr);
}

static void process_event(struct epoll_event event)
{
    uint8_t *event_type = (uint8_t *)event.data.ptr;
    if (event_type == NULL) {
        return;
    }

    uniform_socket_context *socket_ctx = (uniform_socket_context *)(void *)((uint8_t *)HUIO_CONTAINER_OF(event_type,
        uniform_socket_context, socket_events) - (*event_type));

    if (*event_type == SOCKET_EVENT_TYPE_CLEANUP) {
        uninit_full_socket_context(socket_ctx);
        return;
    }

    uint32_t events = event.events;
    if (EPOLLIN & events) {
        int res = recvmmsg(socket_ctx->socket_fd, socket_ctx->recv_msg_header, MAX_RECV_BATCH_SIZE, 0, NULL);
        if (res < 0) {
            if (errno != EAGAIN && errno != EWOULDBLOCK) {
                UNIFORM_IO_LOG_ERR("recvmmsg failed: %s", strerror(errno));
            }
        } else {
            process_recv_msg(socket_ctx, res);
        }
    }

    if (EPOLLOUT & events) {
        (void)send_pending_data_msg(socket_ctx);
    }

    // EPOLLERR
    if (EPOLLERR & events) {
        int err_num = 0;
        socklen_t opt_len = sizeof(err_num);
        ssize_t ret = getsockopt(socket_ctx->socket_fd, SOL_SOCKET, SO_ERROR, &err_num, &opt_len);
        if (ret < 0) {
            UNIFORM_IO_LOG_ERR("error code:%u, %s", errno, "getsockopt(SO_ERROR) failed");
        } else {
            UNIFORM_IO_LOG_ERR("error code:%d, %s", err_num, "socket error event");
            network_err_callback(err_num, socket_ctx);
        }
    }
}

int process_execution_context(uniform_proc_context *proc_context)
{
    UNIFORM_LOCK_ACQUIRE(&proc_context->execution_ctx_list_lock);
    if (uniform_is_list_empty(&proc_context->execution_ctx_list)) {
        UNIFORM_LOCK_RELEASE(&proc_context->execution_ctx_list_lock);
        return -1;
    }

    uint64_t min_next_run_time = UINT64_MAX;
    bidirect_list_entry *cur = proc_context->execution_ctx_list.next;
    while (cur != &proc_context->execution_ctx_list) {
        uniform_execution_context *execution_ctx = (uniform_execution_context *)cur;
        cur = cur->next;

        uint64_t next_run_time = 0;
        if (!execution_ctx->execution_entry(execution_ctx->context, UINT64_MAX, &next_run_time)) {
            bidirect_list_remove_entry(&execution_ctx->node);
            uniform_free(execution_ctx);
            continue;
        }
        if (min_next_run_time > next_run_time) {
            min_next_run_time = next_run_time;
        }
    }

    UNIFORM_LOCK_RELEASE(&proc_context->execution_ctx_list_lock);
    if (min_next_run_time == UINT64_MAX) {
        return -1;
    }
    return (int)((int64_t)((min_next_run_time + HUIO_US_PER_HALF_MS) / HUIO_US_PER_MS));
}

/*******************************************************************************
  函 数 名		:  io_loop_epoll
  功能描述		:  循环 事件处理
  输入参数		:  context 参数
  输入参数		:  wait time参数
  返 回 值		:  bool 事件处理结果
*******************************************************************************/
bool io_loop(uniform_proc_context **ctx, int wait_time)
{
    uniform_proc_context *proc_ctx = *ctx;
    if (!(proc_ctx != NULL && proc_ctx->datapath != NULL)) {
        UNIFORM_IO_LOG_ERR("error code:%d, io loop failed", CODE_PARAM_ERROR);
        return false;
    }

    if (proc_ctx->datapath->stop) {
        if (proc_ctx->datapath->own_thread) {
            // set completion event
            uniform_event_trigger(&proc_ctx->complete_event);
        }
        return true;
    }

    struct epoll_event events[MAX_EPOLL_EVENTS];
    int event_num = epoll_wait(proc_ctx->epoll_fd, events, MAX_EPOLL_EVENTS, wait_time);
    if (event_num == 0) {
        return true;
    }

    for (int i = 0; i < event_num; i++) {
        if (events[i].data.fd == proc_ctx->event_fd) {
            eventfd_t event_val;
            (void)eventfd_read(proc_ctx->event_fd, &event_val);
            continue;
        }
        process_event(events[i]);
    }
    return true;
}

static void proc_context_init_external_execution(uniform_proc_context *proc_context)
{
    uniform_event_init(&proc_context->complete_event);
    UNIFORM_LOCK_INIT(&proc_context->execution_ctx_list_lock, false);
    bidirect_list_init(&proc_context->execution_ctx_list);
}

static void proc_context_uninit_external_execution(uniform_proc_context *proc_context)
{
    UNIFORM_LOCK_ACQUIRE(&proc_context->execution_ctx_list_lock);
    bidirect_list_entry *cur = proc_context->execution_ctx_list.next;
    while (cur != &proc_context->execution_ctx_list) {
        uniform_execution_context *execution_ctx = (uniform_execution_context *)cur;
        cur = cur->next;
        uniform_free(execution_ctx);
    }
    UNIFORM_LOCK_RELEASE(&proc_context->execution_ctx_list_lock);
    UNIFORM_LOCK_UNINIT(&proc_context->execution_ctx_list_lock);
}

static int init_proc_context(uniform_datapath *datapath, uniform_proc_context *proc_context)
{
    int status = CODE_SUCCESS;
    int epoll_fd = INVALID_FD;
    int event_fd = INVALID_FD;

    uint32_t max_payload_len = (uint32_t)huio_max_recv_udp_payload_length();
    uint32_t recv_data_size = datapath->extra_recv_length + (uint32_t)sizeof(uniform_recv_block) + max_payload_len;
    uniform_memory_pool_init(recv_data_size, &proc_context->recv_block_pool, !datapath->own_thread);
    uniform_memory_pool_init(max_payload_len, &proc_context->send_buffer_data_pool, !datapath->own_thread);
    uniform_memory_pool_init(sizeof(uniform_buffer), &proc_context->send_buffer_pool, !datapath->own_thread);
    uniform_memory_pool_init(sizeof(uniform_send_data), &proc_context->send_data_pool, !datapath->own_thread);

    epoll_fd = epoll_create1(EPOLL_CLOEXEC);
    if (epoll_fd < 0) {
        status = errno;
        goto Exit;
    }
    event_fd = eventfd(0, O_CLOEXEC | O_NONBLOCK);
    if (event_fd < 0) {
        status = errno;
        goto Exit;
    }

    struct epoll_event ee;
    size_t ee_size = sizeof(ee);
    (void)memset_s(&ee, ee_size, 0, ee_size);
    ee.data.fd = event_fd;
    ee.events = EPOLLIN;
    int ret = epoll_ctl(epoll_fd, EPOLL_CTL_ADD, event_fd, &ee);
    if (ret != 0) {
        status = errno;
        goto Exit;
    }

    proc_context_init_external_execution(proc_context);

    proc_context->epoll_fd = epoll_fd;
    proc_context->event_fd = event_fd;
    proc_context->datapath = datapath;
    proc_context->thread_id = 0;

    uniform_event_init(&proc_context->complete_event);

Exit:
    if (status != CODE_SUCCESS) {
        UNIFORM_IO_LOG_ERR("init proc context error. error code:%u", status);
        if (event_fd != INVALID_FD) {
            (void)close(event_fd);
            event_fd = INVALID_FD;
        }
        if (epoll_fd != INVALID_FD) {
            (void)close(epoll_fd);
            epoll_fd = INVALID_FD;
        }
        uniform_memory_pool_uninit(&proc_context->send_data_pool);
        uniform_memory_pool_uninit(&proc_context->send_buffer_pool);
        uniform_memory_pool_uninit(&proc_context->send_buffer_data_pool);
        uniform_memory_pool_uninit(&proc_context->recv_block_pool);
    }
    return status;
}

static void uninit_proc_context(uniform_proc_context *proc_context, bool direct, uint32_t i)
{
    if (proc_context->datapath->own_thread && !direct) {
        const eventfd_t value = 1;
        (void)eventfd_write(proc_context->event_fd, value);
        uniform_event_wait(&proc_context->complete_event);
        uinit_worker(i, true);
    }

    uniform_event_uninit(&proc_context->complete_event);

    proc_context_uninit_external_execution(proc_context);
    (void)epoll_ctl(proc_context->epoll_fd, EPOLL_CTL_DEL, proc_context->event_fd, NULL);
    (void)close(proc_context->event_fd);
    proc_context->event_fd = INVALID_FD;
    (void)close(proc_context->epoll_fd);
    proc_context->epoll_fd = INVALID_FD;

    uniform_memory_pool_uninit(&proc_context->send_data_pool);
    uniform_memory_pool_uninit(&proc_context->send_buffer_pool);
    uniform_memory_pool_uninit(&proc_context->send_buffer_data_pool);
    uniform_memory_pool_uninit(&proc_context->recv_block_pool);
    return;
}

static int hex_to_binary(uniform_proc_config *cfg, char hex, int *proc_number_lenth, uint32_t max_core)
{
    int temp_proc_number_lenth = *proc_number_lenth;
    int num = 0;
    if (hex >= '0' && hex <= '9') {
        num = hex - '0';
    } else if (hex >= 'a' && hex <= 'f') {
        num = (hex - 'a') + NUMBER_CONVERSION_BASE;
    } else if (hex >= 'A' && hex <= 'F') {
        num = (hex - 'A') + NUMBER_CONVERSION_BASE;
    } else {
        return INVALID_FD;
    }

    for (int i = 0; i < BINARY_DISPLACEMENT_LEN; i++) {
        uint32_t bit = ((uint)num >> i) & 1;
        if (bit == 1) {
            if (max_core < (uint16_t)temp_proc_number_lenth) {
                return INVALID_FD;
            }
            cfg->proc_list[cfg->proc_number] = (uint16_t)temp_proc_number_lenth;
            cfg->proc_number++;
        }
        temp_proc_number_lenth++;
    }
    *proc_number_lenth = temp_proc_number_lenth;
    return CODE_SUCCESS;
}

static uniform_proc_config *parse_proc_cfg(epoll_usr_config *usr_cfg)
{
    char* core_mask = usr_cfg->common.core_mask;
    // parse proc number and proc list from core_mask, eg: 0xc0 -> 2, [6,7]
    uniform_proc_config *cfg = (uniform_proc_config *)uniform_alloc(sizeof(uniform_proc_config));
    if (cfg == NULL) {
        return NULL;
    }

    if (!usr_cfg->set_affinity) {
        cfg->proc_number = usr_cfg->worker_count;
        cfg->proc_list = NULL;
        return cfg;
    }

    cfg->proc_number = 0;
    cfg->proc_list = (uint16_t *)uniform_alloc(CORE_ENABLE_ARRAY_LENGTH);
    if (cfg->proc_list == NULL) {
        uniform_free(cfg);
        return NULL;
    }

    size_t str_len = strlen(core_mask);
    // 默认字符串为0x模式
    int proc_number_lenth = 0;
    int res = CODE_SUCCESS;
    uint32_t max_core = get_processors_count();
    for (size_t i = str_len - 1; i >= CORE_MASK_HEAD_LEN; i--) {
        res = hex_to_binary(cfg, core_mask[i], &proc_number_lenth, max_core);
        if (res != CODE_SUCCESS) {
            break;
        }
    }

    if (cfg->proc_number == 0 || res != CODE_SUCCESS) {
        UNIFORM_IO_LOG_ERR("Failed to parse core_mask. The default value 0x4 is used.");
        proc_number_lenth = 0;
        res = CODE_SUCCESS;
        (void)memset_s(cfg->proc_list, CORE_ENABLE_ARRAY_LENGTH, 0, CORE_ENABLE_ARRAY_LENGTH);
        cfg->proc_number = 0;
        res = hex_to_binary(cfg, DEFAULT_CORE_MASK, &proc_number_lenth, max_core);
        if (res != CODE_SUCCESS) {
            uniform_free(cfg->proc_list);
            cfg->proc_list = NULL;
            uniform_free(cfg);
            cfg = NULL;
        }
    }
    return cfg;
}

static uniform_proc_config *cal_proc_config(epoll_usr_config *usr_cfg, bool own_thread)
{
    if (own_thread) {
        return parse_proc_cfg(usr_cfg);
    }

    uniform_proc_config *cfg = (uniform_proc_config *)uniform_alloc(sizeof(uniform_proc_config));
    if (cfg == NULL) {
        return NULL;
    }

    cfg->proc_list = (uint16_t *)uniform_alloc(CORE_ENABLE_ARRAY_LENGTH);
    if (cfg->proc_list == NULL) {
        uniform_free(cfg);
        return NULL;
    }

    cfg->proc_number = CORE_ENABLE_ARRAY_LENGTH / sizeof(uint16_t);
    for (uint32_t i = 0; i < cfg->proc_number; ++i) {
        cfg->proc_list[i] = (uint16_t)i;
    }
    return cfg;
}

static int init_epoll_datapath(epoll_usr_config *cfg, const uniform_config *config)
{
    uniform_proc_config *proc_cfg = cal_proc_config(cfg, config->own_thread);
    if (proc_cfg == NULL) {
        return CODE_OUT_OF_MEMORY;
    }

    int status = CODE_SUCCESS;
    size_t dp_size = sizeof(uniform_datapath) + proc_cfg->proc_number * sizeof(uniform_proc_context);
    g_epoll_dp = (uniform_datapath *)uniform_alloc(dp_size);
    if (g_epoll_dp == NULL) {
        status = CODE_OUT_OF_MEMORY;
        goto Exit;
    }
    (void)memset_s(g_epoll_dp, dp_size, 0, dp_size);

    g_epoll_dp->proc_config = proc_cfg;
    g_epoll_dp->stop = false;
    g_epoll_dp->mtu = config->mtu;
    g_epoll_dp->own_thread = config->own_thread;
    uniform_init_stop_event(&g_epoll_dp->datapath_stop_event);

    for (uint32_t i = 0; i < g_epoll_dp->proc_config->proc_number; i++) {
        status = init_proc_context(g_epoll_dp, &g_epoll_dp->proc_contexts[i]);
        if (status != CODE_SUCCESS) {
            g_epoll_dp->stop = true;
            for (uint32_t j = 0; j < i; j++) {
                uninit_proc_context(&g_epoll_dp->proc_contexts[j], true, j);
                g_epoll_dp->proc_contexts[j].datapath = NULL;
            }
            goto Exit;
        }
    }

    if (g_epoll_dp->own_thread && !workers_init(g_epoll_dp)) {
        status = CODE_WORKS_ERROR;
    }

    UNIFORM_IO_LOG_INFO("dataPath initialized, procCount:%u ownThread:%d", proc_cfg->proc_number, config->own_thread);
Exit:
    if (status != CODE_SUCCESS) {
        UNIFORM_IO_LOG_ERR("error code:%d, init epoll_dp datapath failed", status);
        uniform_free(proc_cfg->proc_list);
        uniform_free(proc_cfg);

        if (g_epoll_dp != NULL) {
            uniform_uninit_stop_event(&g_epoll_dp->datapath_stop_event);
        }
        uniform_free(g_epoll_dp);
        g_epoll_dp = NULL;
    }

    return status;
}

/******************************************************************************
  函 数 名		:  datapath_init_epoll
  功能描述		:  初始化datapath
  输入参数		:  config 参数
  返 回 值		:  int 结果状态码
*******************************************************************************/
int datapath_init_epoll(const uniform_config *config)
{
    (void)uniform_io_log_init();
    if (config->mtu < MIN_MTU_LENGTH_EPOLL) {
        UNIFORM_IO_LOG_ERR("mtu < 1280.");
        return CODE_PARAM_ERROR;
    }

    int status = CODE_SUCCESS;

    platform_init();
    check_gso_support();

    epoll_usr_config *cfg = (epoll_usr_config *)uniform_alloc(sizeof(epoll_usr_config));
    if (cfg == NULL) {
        UNIFORM_IO_LOG_ERR("error code:%d, datapath init failed.", CODE_OUT_OF_MEMORY);
        return CODE_OUT_OF_MEMORY;
    }
    size_t len = sizeof(epoll_usr_config);
    (void)memset_s(cfg, len, 0, len);
    status = init_epoll_config(config->core_mask, config->worker_count, config->own_thread, cfg);
    if (status != CODE_SUCCESS) {
        goto Exit;
    }

    status = init_epoll_datapath(cfg, config);
    if (status != CODE_SUCCESS) {
        goto Exit;
    }
    (void)signal(SIGPIPE, SIG_IGN);

Exit:
    if (status != CODE_SUCCESS) {
        UNIFORM_IO_LOG_ERR("error code:%d, datapath init failed.", status);
    }
    uniform_free(cfg->common.core_mask);
    cfg->common.core_mask = NULL;
    uniform_free(cfg);
    return status;
}

/*******************************************************************************
  函 数 名		:  alloc_send_data_epoll
  功能描述		:  申请send_data结构，用于记录一组数据包，每个数据包对应send_data中的一个buffer
  输入参数		:  config socket参数
  返 回 值		:  uniform_send_data 结构地址
*******************************************************************************/
static uniform_send_data *alloc_send_data(uniform_socket *socket)
{
    DEBUG_ASSERT(socket != NULL);
    uniform_proc_context *proc_context;
    if (!g_epoll_dp->own_thread) {
        if (socket->is_child) {
            proc_context = socket->server_socket_context->proc_context;
        } else {
            proc_context = socket->socket_contexts[0].proc_context;
        }
    } else {
        uint32_t curr_proc = get_proc_id() % g_epoll_dp->proc_config->proc_number;
        proc_context = &g_epoll_dp->proc_contexts[curr_proc];
    }
    uniform_send_data *send_data = uniform_memory_pool_alloc(&proc_context->send_data_pool);
    if (send_data == NULL) {
        UNIFORM_IO_LOG_WARN("alloc send_data from pool failed");
        return NULL;
    }

    send_data->buffer_count = 0;
    send_data->sent_buffer_count = 0;
    send_data->proc_context = proc_context;
    send_data->is_pending = false;
    bidirect_list_init(&send_data->data_link);

    return send_data;
}

/*******************************************************************************
  函 数 名		:  alloc_send_data_buffer_epoll
  功能描述		:  申请一个buffer，用于保存一个udp包
  输入参数		:  send_data 一组发送数据, 发送数据长度
  输入参数		:  buffer_len 发送数据长度
  返 回 值		:  uniform_buffer buffer地址
*******************************************************************************/
static uniform_buffer *alloc_send_data_buffer(uniform_send_data *send_data, uint16_t buffer_len)
{
    DEBUG_ASSERT(send_data != NULL && send_data->proc_context != NULL);
    uniform_buffer *buffer = (uniform_buffer *)uniform_memory_pool_alloc(&send_data->proc_context->send_buffer_pool);
    if (buffer == NULL) {
        UNIFORM_IO_LOG_WARN("alloc buffer from pool failed");
        return NULL;
    }
    buffer->length = buffer_len;
    buffer->buffer_ptr = (uint8_t *)uniform_memory_pool_alloc(&send_data->proc_context->send_buffer_data_pool);
    if (buffer->buffer_ptr == NULL) {
        UNIFORM_IO_LOG_WARN("alloc buffer data from pool failed");
        uniform_memory_pool_free(&send_data->proc_context->send_buffer_pool, buffer);
        return NULL;
    }

    return buffer;
}

/*******************************************************************************
  函 数 名		:  alloc_send_buffer
  功能描述		:  申请一个buffer，如果没有send_data，自动申请一个，然后在相同proc上申请buffer
  输入参数		:  uniform_socket socket指针
  输出参数		:  None
  返 回 值		:  uniform_buffer buffer指针
*******************************************************************************/
uniform_buffer *alloc_send_buffer_epoll(void *socket, uint16_t buffer_len)
{
    uniform_socket *socket_in = (uniform_socket *)socket;
    if (socket_in == NULL || g_epoll_dp == NULL) {
        UNIFORM_IO_LOG_ERR("alloc buffer failed, uninitialized");
        return NULL;
    }
    // use MAX_UDP_PAYLOAD_LEN
    if (buffer_len > g_epoll_dp->mtu) {
        UNIFORM_IO_LOG_ERR("alloc send buffer length %hu failed, mtu %hu", buffer_len, g_epoll_dp->mtu);
        return NULL;
    }

    if (socket_in->curr_send_data == NULL) {
        socket_in->curr_send_data = alloc_send_data(socket_in);
        if (socket_in->curr_send_data == NULL) {
            return NULL;
        }
    }

    return alloc_send_data_buffer(socket_in->curr_send_data, buffer_len);
}

/*******************************************************************************
  函 数 名		:  socket_send
  功能描述		:  发送接口，批量发送send_data->buffers，状态为成功，挂载数据，如果状态不为成功则不加挂数据
  输入参数		:  socket 参数
  输入参数		:  send_buffer 参数
  输入参数		:  remote_addr 参数
  返 回 值		:  int 发送状态，0为success
*******************************************************************************/
int socket_send_epoll(void *socket, uniform_buffer *send_buffer, uniform_addr *remote_addr, uint8_t ecn)
{
    if (g_epoll_dp == NULL) {
        return CODE_PARAM_ERROR;
    }
    int res = CODE_SUCCESS;
    uniform_socket *socket_in = (uniform_socket *)socket;
    if (socket_in == NULL || send_buffer == NULL || remote_addr == NULL ||
        (remote_addr->ip.sa_family == AF_INET && remote_addr->ipv4.sin_addr.s_addr == INADDR_ANY) ||
        (remote_addr->ip.sa_family == AF_INET6 && IN6_IS_ADDR_UNSPECIFIED(&remote_addr->ipv6.sin6_addr)) ||
        send_buffer->length == 0 ||
        send_buffer->length > g_epoll_dp->mtu) {
        return CODE_PARAM_ERROR;
    }

    if (socket_in->curr_send_data == NULL) {
        socket_in->curr_send_data = alloc_send_data(socket_in);
        if (socket_in->curr_send_data == NULL) {
            UNIFORM_IO_LOG_ERR("alloc send_data failed");
            return CODE_OUT_OF_MEMORY;
        }
        socket_in->curr_send_data->remote_addr = *remote_addr;
        socket_in->remote_addr = *remote_addr;
    }

    uniform_send_data *send_data = socket_in->curr_send_data;
    bool dst_changed = (memcmp(&send_data->remote_addr, remote_addr, sizeof(uniform_addr)) != 0);
    // 地址变化或block已满时刷新缓冲区，发送已有报文
    if (send_data->buffer_count >= MAX_SEND_BATCH_SIZE || dst_changed) {
        res = do_socket_send(socket_in, send_data, false);
        if (res != CODE_SUCCESS && res != CODE_SEND_PENDING) {
            free_send_data(send_data);
            socket_in->curr_send_data = NULL;
        }
        res = (res == CODE_SEND_PENDING) ? CODE_SUCCESS : res;

        // 待发送buffer加入新send_data
        socket_in->curr_send_data = alloc_send_data(socket_in);
        if (socket_in->curr_send_data == NULL) {
            UNIFORM_IO_LOG_ERR("alloc send_data failed");
            return CODE_OUT_OF_MEMORY;
        }
        socket_in->curr_send_data->remote_addr = *remote_addr;
        socket_in->remote_addr = *remote_addr;
    }
    // 前面状态为成功，挂载数据，如果状态不为成功则不加挂数据
    if (res == CODE_SUCCESS) {
        socket_in->curr_send_data->buffers[socket_in->curr_send_data->buffer_count] = send_buffer;
        socket_in->curr_send_data->ecn[socket_in->curr_send_data->buffer_count++] = ecn;
    }

    return res;
}

/*******************************************************************************
  函 数 名		:  flush_send_epoll
  功能描述		:  立即发送数据
  输入参数		:  socket 参数
  返 回 值		:  int 发送状态，0为success
*******************************************************************************/
int flush_send_epoll(void *socket)
{
    if (g_epoll_dp == NULL) {
        return CODE_PARAM_ERROR;
    }
    uniform_socket *socket_in = (uniform_socket *)socket;
    if (socket_in == NULL || socket_in->curr_send_data == NULL) {
        return CODE_PARAM_ERROR;
    }

    int res = do_socket_send(socket_in, socket_in->curr_send_data, false);
    if (res != CODE_SUCCESS && res != CODE_SEND_PENDING) {
        // 发送失败时直接释放，或返回给EAT重试？
        free_send_data(socket_in->curr_send_data);
    }
    // pending时curr_send_data已经挂到链上，由IO后续释放
    socket_in->curr_send_data = NULL;
    return (res == CODE_SEND_PENDING) ? CODE_SUCCESS : res;
}

/*******************************************************************************
  函 数 名		:  datapath_uninit_epoll
  功能描述		:  注销datapath
  输入参数		:  None
  返 回 值		:  None
*******************************************************************************/
void datapath_uninit_epoll(void)
{
    if (g_epoll_dp == NULL) {
        return;
    }

    // wait all sockets to be destroyed
    uniform_wait_stop_event(&g_epoll_dp->datapath_stop_event, DEFAULT_DATAPATH_RELEASED_TIME);
    uniform_uninit_stop_event(&g_epoll_dp->datapath_stop_event);

    g_epoll_dp->stop = true;

    for (uint32_t i = 0; i < g_epoll_dp->proc_config->proc_number; i++) {
        uninit_proc_context(&g_epoll_dp->proc_contexts[i], false, i);
        g_epoll_dp->proc_contexts[i].datapath = NULL;
    }

    if (g_epoll_dp->own_thread) {
        uinit_workers(false);
    }

    uniform_free(g_epoll_dp->proc_config->proc_list);
    g_epoll_dp->proc_config->proc_list = NULL;
    uniform_free(g_epoll_dp->proc_config);
    g_epoll_dp->proc_config = NULL;

    uniform_free(g_epoll_dp);
    g_epoll_dp = NULL;
}

static int destroy_udp_child_socket(uniform_socket *socket)
{
    if (socket->curr_send_data != NULL) {
        for (uint32_t i = 0; i < socket->curr_send_data->buffer_count; i++) {
            if (socket->curr_send_data->buffers[i] != NULL) {
                uniform_free(socket->curr_send_data->buffers[i]->buffer_ptr);
                socket->curr_send_data->buffers[i]->buffer_ptr = NULL;
                uniform_free(socket->curr_send_data->buffers[i]);
                socket->curr_send_data->buffers[i] = NULL;
            }
        }
        uniform_free(socket->curr_send_data);
        socket->curr_send_data = NULL;
    }
    socket->client_context = NULL;
    socket->server_socket_context = NULL;
    atomic_fetch_sub(&socket->base_socket->ref_count, 1);
    socket->base_socket = NULL;
    uniform_free(socket);
    return CODE_SUCCESS;
}

static void destroy_udp_socket_contexts(uniform_socket *socket)
{
    for (uint32_t i = 0; i < socket->contexts_count; i++) {
        uninit_socket_context(&socket->socket_contexts[i]);
    }
    // wait util all socket context down
    uniform_wait_stop_event(&socket->socket_stop_event, DEFAULT_SOCKET_RELEASED_TIME);

    // if wait timeout, uninit socket_context directly
    for (uint32_t i = 0; i < socket->contexts_count; i++) {
        if (socket->socket_contexts[i].clean_fd != INVALID_FD) {
            uninit_full_socket_context(&socket->socket_contexts[i]);
        }
    }
}

static int destroy_udp_socket(uniform_socket *socket)
{
    if (atomic_load(&socket->ref_count) > 0) {
        UNIFORM_IO_LOG_ERR("The sub-socket has not been deregistered. Stop deregistering the primary socket.");
        return CODE_INTERNAL_ERROR;
    }

    destroy_udp_socket_contexts(socket);
    uniform_release_stop_reference(&g_epoll_dp->datapath_stop_event);
    uniform_uninit_stop_event(&socket->socket_stop_event);

    for (uint32_t i = 0; i < socket->contexts_count; i++) {
        UNIFORM_LOCK_UNINIT(&socket->socket_contexts[i].pending_send_lock);
    }

    if (socket->client_context != NULL && socket->copy_client_ctx) {
        uniform_free(socket->client_context);
    }
    socket->client_context = NULL;
    if (socket->curr_send_data != NULL) {
        for (uint32_t i = 0; i < socket->curr_send_data->buffer_count; i++) {
            if (socket->curr_send_data->buffers[i] != NULL) {
                uniform_free(socket->curr_send_data->buffers[i]->buffer_ptr);
                uniform_free(socket->curr_send_data->buffers[i]);
            }
        }
        uniform_free(socket->curr_send_data);
    }
    uniform_free(socket);

    return CODE_SUCCESS;
}

/*******************************************************************************
  函 数 名		:  destroy_udp_socket
  功能描述		:  注销socket
  输入参数		:  socket
  返 回 值		:  None
*******************************************************************************/
int destroy_udp_socket_epoll(void *socket)
{
    if (g_epoll_dp == NULL) {
        return CODE_PARAM_ERROR;
    }
    if (socket == NULL) {
        return CODE_SUCCESS;
    }
    uniform_socket *socket_in = (uniform_socket *)socket;

    if (socket_in->is_child) {
        return destroy_udp_child_socket(socket_in);
    } else {
        return destroy_udp_socket(socket_in);
    }
}

/*******************************************************************************
  函 数 名		:  free_recv_pkt
  功能描述		:  释放接收到的数据parse_data
  输入参数		:  parse_data
  返 回 值		:  None
*******************************************************************************/
void free_recv_pkt_epoll(uniform_recv_data *parse_data)
{
    if (g_epoll_dp == NULL || parse_data == NULL) {
        return;
    }
    uniform_recv_block *recv_block = HUIO_CONTAINER_OF(parse_data, uniform_recv_block, packet);
    if (recv_block->owner == NULL) {
        return;
    }
    uniform_memory_pool_free(recv_block->owner, recv_block);
}

/*******************************************************************************
  函 数 名		:  derive_udp_socket
  功能描述		:  创建子socket
  输入参数		:  socket
  返 回 值		:  void* socket指针
*******************************************************************************/
void *derive_udp_socket_epoll(void *socket_in)
{
    if (g_epoll_dp == NULL || socket_in == NULL) {
        return NULL;
    }
    uniform_socket *base_socket = (uniform_socket *)socket_in;
    if (base_socket->is_child) {
        return NULL;
    }

    size_t socket_length = sizeof(uniform_socket) + sizeof(uniform_socket_context);
    uniform_socket *cloned_socket = (uniform_socket *)uniform_alloc(socket_length);
    if (cloned_socket == NULL) {
        return NULL;
    }

    cloned_socket->remote_addr = base_socket->remote_addr;
    cloned_socket->local_addr = base_socket->local_addr;
    cloned_socket->copy_client_ctx = false;
    cloned_socket->client_context = NULL;
    cloned_socket->is_server = false;
    cloned_socket->is_child = true;
    cloned_socket->curr_send_data = NULL;
    cloned_socket->base_socket = base_socket;

    if (!g_epoll_dp->own_thread) {
        cloned_socket->server_socket_context = &base_socket->socket_contexts[0];
    } else {
        uint32_t curr_proc = get_current_proc() % base_socket->contexts_count;
        cloned_socket->server_socket_context = &base_socket->socket_contexts[curr_proc];
    }

    atomic_fetch_add(&base_socket->ref_count, 1);
    return (void *)cloned_socket;
}

/******************************************************************************
  函 数 名		:  get_mtu_epoll
  功能描述		:  获得uniform_datapath保存的mtu
  输入参数		:  None
  返 回 值		:  mtu 值，异常情况返回0值
*******************************************************************************/
uint16_t get_mtu_epoll(void)
{
    if (g_epoll_dp == NULL) {
        return 0;
    }
    return g_epoll_dp->mtu;
}

void *get_worker_epoll(uint32_t index)
{
    if (g_epoll_dp) {
        return (void *)&g_epoll_dp->proc_contexts[index % g_epoll_dp->proc_config->proc_number];
    }
    return NULL;
}

int add_execution_context(
    void *worker, void *context, bool (*execution_entry)(void *context, uint64_t timeout, uint64_t *next_timeout))
{
    if (worker == NULL || execution_entry == NULL) {
        return CODE_PARAM_ERROR;
    }
    uniform_proc_context *proc_context = (uniform_proc_context *)worker;
    uniform_execution_context *execution_ctx =
        (uniform_execution_context *)uniform_alloc(sizeof(uniform_execution_context));
    if (execution_ctx == NULL) {
        return CODE_OUT_OF_MEMORY;
    }
    execution_ctx->context = context;
    execution_ctx->execution_entry = execution_entry;

    UNIFORM_LOCK_ACQUIRE(&proc_context->execution_ctx_list_lock);
    bidirect_list_insert_end(&proc_context->execution_ctx_list, &execution_ctx->node);
    UNIFORM_LOCK_RELEASE(&proc_context->execution_ctx_list_lock);
    return CODE_SUCCESS;
}

int delete_execution_context(void *worker, void *context)
{
    if (worker == NULL) {
        return CODE_PARAM_ERROR;
    }

    uniform_proc_context *proc_context = (uniform_proc_context *)worker;

    UNIFORM_LOCK_ACQUIRE(&proc_context->execution_ctx_list_lock);
    bidirect_list_entry *cur = proc_context->execution_ctx_list.next;
    while (cur != &proc_context->execution_ctx_list) {
        uniform_execution_context *execution_ctx = (uniform_execution_context *)cur;
        if (execution_ctx->context == context) {
            bidirect_list_remove_entry(&execution_ctx->node);
            uniform_free(execution_ctx);
            break;
        }
        cur = cur->next;
    }
    UNIFORM_LOCK_RELEASE(&proc_context->execution_ctx_list_lock);
    return CODE_SUCCESS;
}

void wakeup_execution_context(void *worker, void *context)
{
    if (worker) {
        uniform_proc_context *proc_context = (uniform_proc_context *)worker;
        const eventfd_t value = 1;
        (void)eventfd_write(proc_context->event_fd, value);
    }
}

void *get_proc_context_of_current_core_epoll(uint32_t proc_index)
{
    if ((g_epoll_dp == NULL) || g_epoll_dp->own_thread) {
        UNIFORM_IO_LOG_WARN("dataPath not initialized, or datapath own thread");
        return NULL;
    }

    if (proc_index < g_epoll_dp->proc_config->proc_number) {
        g_current_proc_index = proc_index;
        return (void *)&g_epoll_dp->proc_contexts[proc_index];
    }

    UNIFORM_IO_LOG_WARN("exceeds max count %u of proc context", g_epoll_dp->proc_config->proc_number);
    return NULL;
}

void proc_context_run_loop_epoll(void *ctx)
{
    if (g_epoll_dp && (!g_epoll_dp->own_thread) && (ctx != NULL)) {
        uniform_proc_context *proc_context = (uniform_proc_context *)ctx;
        (void)io_loop(&proc_context, 0);
    }
}

void put_proc_context_epoll(const void *ctx)
{
    (void)ctx;
    g_current_proc_index = UINT32_MAX;
}

uint16_t get_local_port_epoll(void *socket)
{
    if (socket == NULL) {
        return 0;
    }
    uniform_socket *base_socket = (uniform_socket *)socket;
    if (base_socket->local_addr.ip.sa_family == AF_INET6) {
        return base_socket->local_addr.ipv6.sin6_port;
    }
    return base_socket->local_addr.ipv4.sin_port;
}