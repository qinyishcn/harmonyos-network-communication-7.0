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

#ifndef HUIO_DATAPATH_EPOLL_H
#define HUIO_DATAPATH_EPOLL_H

#include "huio_datapath_config_epoll.h"
#include "huio_api_epoll.h"
#include "huio_platform_posix.h"

#include <cJSON.h>
#include <stdbool.h>
#include <sys/epoll.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CORE_ENABLE_ARRAY_LENGTH 256
#define RCVBUF_LENGTH 16000000
#define MEMORY_PEDING_SEND_DATA_LEN_MAX 256

#define LARGE_SEND_BUFFER_SIZE 0xFFFF
#define DATAPATH_FEATURE_SEND_SEGMENTATION 0x0004

#define MAX_SOCKET_EVENT_TYPE 2
#define SOCKET_EVENT_TYPE_SOCKET 1
#define SOCKET_EVENT_TYPE_CLEANUP 0

#define MAX_EPOLL_EVENTS 32

#define CORE_MASK_HEAD_LEN 2
#define NUMBER_CONVERSION_BASE 10
#define BINARY_DISPLACEMENT_LEN 4

#define MAX_CONTROL_BUFFER_SIZE (CMSG_SPACE(sizeof(struct in6_pktinfo)) + CMSG_SPACE(sizeof(int)))

#define ARRAYSIZE(A) (sizeof(A) / sizeof((A)[0]))

typedef struct uniform_datapath uniform_datapath;
typedef struct uniform_socket uniform_socket;

typedef struct uniform_proc_config {
    // Numbered list of the number of enabled cores
    uint16_t *proc_list;
    // Total number of open cores
    uint32_t proc_number;
} uniform_proc_config;

typedef struct uniform_execution_context {
    bidirect_list_entry node;
    void *context;
    bool (*execution_entry)(void *context, uint64_t timeout, uint64_t *next_timeout);
} uniform_execution_context;

typedef struct uniform_proc_context {
    // reference to datapath array
    uniform_datapath *datapath;

    // epoll fd for this worker
    int epoll_fd;

    // event fd for this worker
    int event_fd;

    // thread id for this worker
    uint64_t thread_id;

    uniform_event complete_event;

    // recv memory pool
    uniform_memory_pool recv_block_pool;

    // pool for uniform_buffer
    uniform_memory_pool send_buffer_pool;

    uniform_memory_pool send_buffer_data_pool;

    uniform_memory_pool send_data_pool;

    uniform_lock execution_ctx_list_lock;
    bidirect_list_entry execution_ctx_list;
} uniform_proc_context;

// used by epoll/xdp
struct uniform_datapath {
    uniform_stop_event datapath_stop_event;
    bool own_thread;
    volatile bool stop;

    uint16_t mtu;
    uint32_t extra_recv_length;

    uniform_proc_config *proc_config;

    uniform_proc_context proc_contexts[];
};

// is this struct necessary? move payload,route,owner into packet?
typedef struct uniform_recv_block {
    uniform_memory_pool *owner;
    uniform_recv_data packet;
    uint8_t payload[0];
} uniform_recv_block;

typedef struct uniform_msg_control_buffer {
    char data[CMSG_SPACE(sizeof(struct in6_pktinfo)) + CMSG_SPACE(sizeof(struct in_pktinfo)) +
              2 * CMSG_SPACE(sizeof(int))];
} uniform_msg_control_buffer;

struct gso_config_param {
    struct msghdr gso_mhdr;
    char gso_msg_control[MAX_CONTROL_BUFFER_SIZE];
    struct iovec gso_iovs[MAX_SEND_BATCH_SIZE * NUM_IOVEC_PER_PACKET];
};

typedef struct uniform_send_data {
    // total send buffer count
    uint32_t buffer_count;
    // already sent buffer count
    uint32_t sent_buffer_count;

    // link to hold data list
    bidirect_list_entry data_link;

    uniform_proc_context *proc_context;

    // send buffers
    uniform_buffer *buffers[MAX_SEND_BATCH_SIZE];

    // send ecn
    uint8_t ecn[MAX_SEND_BATCH_SIZE];

    // send control buffer
    char control_buffer[MAX_SEND_BATCH_SIZE][MAX_CONTROL_BUFFER_SIZE];

    // send iovecs
    struct iovec iovs[MAX_SEND_BATCH_SIZE * NUM_IOVEC_PER_PACKET];

    bool is_pending;

    uniform_addr remote_addr;
    struct gso_config_param gso_conf;
} uniform_send_data;

// internal socket context for send/recv data
typedef struct uniform_socket_context {
    // the socket this context belong to
    uniform_socket *socket;

    // worker context of this socket
    uniform_proc_context *proc_context;

    // event register in epoll, 0 for cleanup, 1 for socket
    uint8_t socket_events[MAX_SOCKET_EVENT_TYPE];

    // socket fd
    int socket_fd;

    // clean event fd
    int clean_fd;

    // recv iov
    struct iovec recv_iov[MAX_RECV_BATCH_SIZE];

    // recv control msg
    uniform_msg_control_buffer recv_msg_control[MAX_RECV_BATCH_SIZE];

    // recv msg header
    struct mmsghdr recv_msg_header[MAX_RECV_BATCH_SIZE];

    // batch recv data
    uniform_recv_block *recv_blocks[MAX_RECV_BATCH_SIZE];

    // pending send data
    bidirect_list_entry pending_send_data;

    // pending send data len;  Max = 256
    volatile int pending_send_data_len;

    // pending send data lock
    uniform_lock pending_send_lock;
} uniform_socket_context;

struct uniform_socket {
    // remote addr
    uniform_addr remote_addr;

    // local addr
    uniform_addr local_addr;

    udp_callbacks callbacks;

    // client/callback context
    void *client_context;

    // uniform_send_data
    uniform_send_data *curr_send_data;

    // is client or server
    bool is_server;

    // socket stop event
    uniform_stop_event socket_stop_event;

    bool copy_client_ctx;

    // socket reference count
#ifdef __cplusplus
    std::atomic_uint ref_count;
#else
    atomic_uint ref_count;
#endif

    bool is_child;

    uniform_socket_context *server_socket_context;

    uniform_socket *base_socket;

    // socket contexts
    uint32_t contexts_count;
    uniform_socket_context socket_contexts[];
};

int process_execution_context(uniform_proc_context *proc_context);
bool io_loop(uniform_proc_context **ctx, int wait_time);

void free_recv_blocks(uniform_recv_data *parse_data);

void process_recv_msg(uniform_socket_context *socket_ctx, int msg_num);

uint8_t build_mhdrs(const uniform_socket *socket, uniform_send_data *send_data, struct mmsghdr *mhdrs);

#ifdef __cplusplus
}
#endif

#endif
