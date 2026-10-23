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

#ifndef DCP_RPC_LIST_H
#define DCP_RPC_LIST_H

#include "dcp_rpc_data_type.h"
#include "nstackx_list.h"
#include "nstackx_util.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RPC_SEND_LIST_SIZE 100000
#define RPC_RECV_LIST_SIZE 100000
#define RPC_REPLY_LIST_SIZE 100000
#define RPC_STREAM_LIST_SIZE 100000

#define RPC_SEND_FILE_SIZE 100000

typedef struct {
    List head;
    uint32_t maxSize;
    uint32_t size;
    pthread_mutex_t lock;
} MutexList;

typedef struct TagDataList {
    int32_t serviceId;
    MutexList sendBlockList;
    MutexList recvBlockList;
    List innerRecvBlockHead;
    MutexList sendDoneList;
    struct TagDataList *next;
} RpcDataList;

int32_t MutexListInit(MutexList *mutexList, uint32_t maxSize);
void MutexListDestory(MutexList *mutexList);
int32_t MutexListAddNode(MutexList *mutexList, List *element, uint8_t isFront);
int32_t MutexListPopFront(MutexList *mutexList, List **curFront, uint8_t *isPoped);
int32_t SwapRecvBlockListHead(MutexList *mutexList, uint8_t *isEmpty, List *newHead);

// RpcReplyCallbackList manager func
int32_t ReplyCallbackListFind(MutexList *mutexList, ReplyCallbackNode **node, int32_t requestId);
void UrpcCallbackListDeleteAll(MutexList *mutexList);
int32_t ReplyCallbackListInit(MutexList *mutexList);

int32_t RpcListInit(void);
int32_t AddDataList(int32_t serviceId);
void FreeDataNode(RpcDataNode *node);
void CleanDataList(int32_t serviceId);
void DeleteAllDataList(void);
RpcDataList* GetDataListByServiceId(int32_t serviceId);
RpcDataList* GetDataListHead(void);

void FreeRequestIdNode(RpcRequestIdNode *node);
void DestroyRequestIdMutexList(MutexList *mutexList);
void DestroyMutexList(MutexList *mutexList, int32_t destroy);

#ifdef __cplusplus
}
#endif

#endif /* DCP_RPC_LIST_H */
