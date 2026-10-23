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

#ifndef HUIO_API_EPOLL
#define HUIO_API_EPOLL

#include <netinet/in.h>
#include <sys/socket.h>
#include <stdbool.h>

#ifdef __cplusplus
#include <atomic>
#else
#include <stdatomic.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_RECV_BATCH_SIZE 40
#define MAX_SEND_BATCH_SIZE 40

#define NUM_IOVEC_PER_PACKET 1

typedef union uniform_addr {
    struct sockaddr ip;
    struct sockaddr_in ipv4;
    struct sockaddr_in6 ipv6;
} uniform_addr;

typedef struct uniform_addr_info {
    uniform_addr local_addr;
    uniform_addr remote_addr;
} uniform_addr_info;

typedef struct uniform_recv_data {
    uniform_addr_info addr_info;
    uint16_t data_length;
    uint8_t *data;
    uint8_t ecn;
    struct uniform_recv_data *next;
} uniform_recv_data;

typedef struct uniform_buffer {
    uint16_t length;
    uint8_t *buffer_ptr;
} uniform_buffer;

typedef struct uniform_config {
    char *core_mask;
    uint16_t mtu;
    bool own_thread;
    uint16_t worker_count;
} uniform_config;

// recv callback
typedef void (*recv_callback_handler)(void *client_context, uniform_recv_data *recv_data_chain);

// recv error callback
typedef void (*err_callback_handler)(void *client_context, uniform_addr *remote_addr);

typedef struct udp_callbacks {
    recv_callback_handler recv_callback;
    err_callback_handler recv_err_callback;
    err_callback_handler send_err_callback;
} udp_callbacks;

typedef struct uniform_udp_config {
    uniform_addr *local_addr;

    uniform_addr *remote_addr;

    udp_callbacks callbacks;

    void *callback_context;

    uint32_t context_size;

    int32_t worker_idx;
} uniform_udp_config;

/*******************************************************************************
  函 数 名		:  create_udp_socket
  功能描述		:  创建通用udp socket
  输入参数		:  config socket配置
  输出参数		:  None
  返 回 值		:  uniform_socket* 返回通用socket地址
*******************************************************************************/
void *create_udp_socket_epoll(uniform_udp_config *config);

/*******************************************************************************
  函 数 名		:  socket_uninit_epoll
  功能描述		:  注销socket
  输入参数		:  socket
  返 回 值		:  None
*******************************************************************************/
int destroy_udp_socket_epoll(void *socket);

/*******************************************************************************
  函 数 名		:  socket_send
  功能描述		:  通用发送接口，批量发送send_data->buffers，状态为成功，挂载数据，如果状态不为成功则不加挂数据
  输入参数		:  s 通用socket
  输入参数		:  send_data 通用发送数据
  输出参数		:  None
  返 回 值		:  int 发送状态，0为success
*******************************************************************************/
int socket_send_epoll(void *socket, uniform_buffer *send_buffer, uniform_addr *remote_addr, uint8_t ecn);

/*******************************************************************************
  函 数 名		:  flush_send
  功能描述		:  发送批量数据
  输入参数		:  socket socket
  输出参数		:  None
  返 回 值		:  int 错误码
*******************************************************************************/
int flush_send_epoll(void *socket);

/*******************************************************************************
  函 数 名		:  alloc_send_buffer
  功能描述		:  申请一个buffer
  输入参数		:  socket socket指针
  输入参数		:  buffer_len 包长，最大1472
  输出参数		:  None
  返 回 值		:  uniform_buffer buffer指针
*******************************************************************************/
uniform_buffer *alloc_send_buffer_epoll(void *socket, uint16_t buffer_len);

/*******************************************************************************
  函 数 名		:  free_send_buffer
  功能描述		:  释放send_data中的buffer
  输入参数		:  socket socket
  输入参数		:  buffer 单个发送数据指针
  返 回 值		:  None
*******************************************************************************/
void free_send_buffer_epoll(void *socket, uniform_buffer *buffer);

/*******************************************************************************
  函 数 名		:  datapath_init
  功能描述		:  初始化datapath
  输入参数		:  config 配置
  输出参数		:  None
  返 回 值		:  None
*******************************************************************************/
int datapath_init_epoll(const uniform_config *config);

/*******************************************************************************
  函 数 名		:  datapath_uninit
  功能描述		:  注销datapath
  输入参数		:  None
  输出参数		:  None
  返 回 值		:  None
*******************************************************************************/
void datapath_uninit_epoll(void);

/*******************************************************************************
  函 数 名		:  free_recv_pkt
  功能描述		:  接收到的数据parse_data
  输入参数		:  parse_data
  返 回 值		:  None
*******************************************************************************/
void free_recv_pkt_epoll(uniform_recv_data *parse_data);

/*******************************************************************************
  函 数 名		:  derive_udp_socket
  功能描述		:  创建子socket
  输入参数		:  socket_in server socket
  输出参数		:  None
  返 回 值		:  listen socket
*******************************************************************************/
void *derive_udp_socket_epoll(void *socket_in);

/******************************************************************************
  函 数 名		:  get_mtu_epoll
  功能描述		:  获得uniform_datapath保存的mtu
  输入参数		:  None
  返 回 值		:  mtu 值，异常时返回0值
*******************************************************************************/
uint16_t get_mtu_epoll(void);

uint16_t get_local_port_epoll(void *socket);

void *get_worker_epoll(uint32_t index);
// Add external execution |context| to |worker|, and |worker| will schedule it periodically.
// |execution_entry| return false when it's time to exit, and |worker| will remove external execution |context|.
int add_execution_context(
    void *worker, void *context, bool (*execution_entry)(void *context, uint64_t timeout, uint64_t *next_timeout));
// Delete external execution |context| from |worker|, and |worker| will not schedule it after calling.
int delete_execution_context(void *worker, void *context);
// wakeup io worker to run external execution context specified by |executionId|.
void wakeup_execution_context(void *worker, void *context);

void *get_proc_context_of_current_core_epoll(uint32_t proc_index);

void proc_context_run_loop_epoll(void *ctx);

void put_proc_context_epoll(const void *ctx);

void huio_epoll_constructor(void);

#ifdef __cplusplus
}
#endif

#endif
