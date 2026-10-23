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

#include "dcp_rpc_list.h"

#include "nstackx_error.h"
#include "nstackx_log.h"

#include "securec.h"

#define TAG "NSTACKX_MUTEX_LIST"

RpcDataList g_dataListHead;

int32_t MutexListInit(MutexList *mutexList, uint32_t maxSize)
{
    if (mutexList == NULL || maxSize == 0) {
        LOGE(TAG, "list with lock dosn't exist of maxSize if zero");
        return NSTACKX_EINVAL;
    }
    (void)memset_s(mutexList, sizeof(MutexList), 0, sizeof(MutexList));
    if (PthreadMutexInit(&mutexList->lock, NULL) != 0) {
        LOGE(TAG, "PthreadMutexInit error");
        return NSTACKX_EFAILED;
    }
    ListInitHead(&mutexList->head);
    mutexList->maxSize = maxSize;
    return NSTACKX_EOK;
}

void MutexListDestory(MutexList *mutexList)
{
    PthreadMutexDestroy(&mutexList->lock);
}

int32_t MutexListAddNode(MutexList *mutexList, List *element, uint8_t isFront)
{
    int32_t ret;
    if (PthreadMutexLock(&mutexList->lock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    if (mutexList->size == mutexList->maxSize) {
        LOGE(TAG, "list is full");
        ret = NSTACKX_EFAILED;
    } else {
        if (isFront == NSTACKX_TRUE) {
            ListInsertHead(&mutexList->head, element);
        } else {
            ListInsertTail(&mutexList->head, element);
        }
        ret = NSTACKX_EOK;
        mutexList->size++;
    }
    if (PthreadMutexUnlock(&mutexList->lock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
        return NSTACKX_EFAILED;
    }
    return ret;
}

int32_t MutexListPopFront(MutexList *mutexList, List **curFront, uint8_t *isPoped)
{
    int32_t ret;
    *isPoped = NSTACKX_FALSE;
    if (PthreadMutexLock(&mutexList->lock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    if (mutexList->size == 0) {
        ret = NSTACKX_EFAILED;
    } else {
        *curFront = ListPopFront(&mutexList->head);
        mutexList->size--;
        *isPoped = NSTACKX_TRUE;
        ret = NSTACKX_EOK;
    }
    if (PthreadMutexUnlock(&mutexList->lock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
        return NSTACKX_EFAILED;
    }
    return ret;
}

int32_t SwapRecvBlockListHead(MutexList *mutexList, uint8_t *isEmpty, List *newHead)
{
    List *front = NULL;
    List *back = NULL;
    *isEmpty = NSTACKX_FALSE;
    if (PthreadMutexLock(&mutexList->lock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }
    if (mutexList->size == 0) {
        *isEmpty = NSTACKX_TRUE;
    } else {
        front = mutexList->head.next;
        back = mutexList->head.prev;
        newHead->next = front;
        newHead->prev = back;
        front->prev = newHead;
        back->next = newHead;
        ListInitHead(&mutexList->head);
        mutexList->size = 0;
    }
    if (PthreadMutexUnlock(&mutexList->lock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

int32_t RpcListInit(void)
{
    g_dataListHead.serviceId = -1;
    g_dataListHead.next = 0;

    return NSTACKX_EOK;
}

int32_t AddDataList(int32_t serviceId)
{
    int32_t ret;
    RpcDataList *node;

    LOGI(TAG, "add data list sessionId %d", serviceId);
    node = (RpcDataList *)malloc(sizeof(RpcDataList));
    if (node == NULL) {
        return NSTACKX_EFAILED;
    }

    ret = MutexListInit(&node->sendBlockList, RPC_SEND_LIST_SIZE);
    if (ret != NSTACKX_EOK) {
        free(node);
        return NSTACKX_EFAILED;
    }

    ListInitHead(&node->innerRecvBlockHead);
    if (MutexListInit(&node->recvBlockList, RPC_RECV_LIST_SIZE) != NSTACKX_EOK) {
        LOGE(TAG, "receive block list init error");
        MutexListDestory(&node->sendBlockList);
        free(node);
        return NSTACKX_EFAILED;
    }

    if (MutexListInit(&node->sendDoneList, RPC_RECV_LIST_SIZE) != NSTACKX_EOK) {
        LOGE(TAG, "send done list init error");
        MutexListDestory(&node->sendBlockList);
        MutexListDestory(&node->recvBlockList);
        free(node);
        return NSTACKX_EFAILED;
    }

    node->serviceId = serviceId;
    if (LockUrpcThreadLock() != 0) {
        MutexListDestory(&node->sendBlockList);
        MutexListDestory(&node->recvBlockList);
        MutexListDestory(&node->sendDoneList);
        free(node);
        return NSTACKX_EFAILED;
    }
    node->next = g_dataListHead.next;
    g_dataListHead.next = node;
    if (UnlockUrpcThreadLock() != 0) {
        MutexListDestory(&node->sendBlockList);
        MutexListDestory(&node->recvBlockList);
        MutexListDestory(&node->sendDoneList);
        free(node);
        return NSTACKX_EFAILED;
    }
    return NSTACKX_EOK;
}

void FreeDataNode(RpcDataNode *node)
{
    if (node == NULL) {
        return;
    }

    if (node->buffer != NULL) {
        free(node->buffer);
    }
    free(node);
}

void FreeRequestIdNode(RpcRequestIdNode *node)
{
    for (int32_t index = 0; index < node->semNum; index++) {
        SemDestroy(&(node->sem[index]));
    }
    free(node);
}


void DestroyMutexList(MutexList *mutexList, int32_t destroy)
{
    RpcDataNode *node;

    if (PthreadMutexLock(&mutexList->lock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return;
    }

    while (!ListIsEmpty(&mutexList->head)) {
        node = (RpcDataNode *)ListPopFront(&mutexList->head);
        if (node == NULL) {
            LOGE(TAG, "get a null block");
            continue;
        }

        FreeDataNode(node);
    }

    mutexList->size = 0;

    if (PthreadMutexUnlock(&mutexList->lock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
        return;
    }

    if (destroy) {
        MutexListDestory(mutexList);
    }
}

static void DestroySendDoneMutexList(MutexList *mutexList, int32_t destroy)
{
    RpcTimeNode *node;

    if (PthreadMutexLock(&mutexList->lock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return;
    }

    while (!ListIsEmpty(&mutexList->head)) {
        node = (RpcTimeNode *)ListPopFront(&mutexList->head);
        if (node == NULL) {
            LOGE(TAG, "get a null block");
            continue;
        }

        free(node);
    }

    mutexList->size = 0;

    if (PthreadMutexUnlock(&mutexList->lock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
        return;
    }

    if (destroy) {
        MutexListDestory(mutexList);
    }
}

void DestroyRequestIdMutexList(MutexList *mutexList)
{
    RpcRequestIdNode *node;

    if (PthreadMutexLock(&mutexList->lock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return;
    }

    while (!ListIsEmpty(&mutexList->head)) {
        node = (RpcRequestIdNode *)(void *)ListPopFront(&mutexList->head);
        if (node == NULL) {
            LOGE(TAG, "get a null block");
            continue;
        }

        FreeRequestIdNode(node);
    }

    mutexList->size = 0;

    if (PthreadMutexUnlock(&mutexList->lock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
        return;
    }

    MutexListDestory(mutexList);
}

void CleanDataList(int32_t serviceId)
{
    RpcDataList *node = g_dataListHead.next;

    LOGI(TAG, "delete data list sessionId %d", serviceId);

    while (node) {
        if (node->serviceId == serviceId) {
            break;
        }

        node = node->next;
    }

    if (node != NULL) {
        /* free node in send or recv list */
        DestroyMutexList(&node->sendBlockList, 0);
        DestroyMutexList(&node->recvBlockList, 0);
        DestroySendDoneMutexList(&node->sendDoneList, 0);
    }
}

void DeleteAllDataList(void)
{
    RpcDataList *node = g_dataListHead.next;
    RpcDataList *temp;

    while (node) {
        temp = node;
        node = node->next;
        DestroyMutexList(&temp->sendBlockList, 1);
        DestroyMutexList(&temp->recvBlockList, 1);
        DestroySendDoneMutexList(&temp->sendDoneList, 1);
        free(temp);
    }

    g_dataListHead.next = NULL;
}

RpcDataList* GetDataListByServiceId(int32_t serviceId)
{
    RpcDataList *node = g_dataListHead.next;

    while (node) {
        if (node->serviceId == serviceId) {
            return node;
        }
        node = node->next;
    }

    return NULL;
}

RpcDataList* GetDataListHead(void)
{
    return &g_dataListHead;
}

int32_t ReplyCallbackListFind(MutexList *mutexList, ReplyCallbackNode **node, int32_t requestId)
{
    ReplyCallbackNode *temp = NULL;
    List *list;
    int32_t isFound = NSTACKX_FALSE;

    if (mutexList->size == 0) {
        LOGI(TAG, "callback list size is 0");
        return NSTACKX_EFAILED;
    }

    if (PthreadMutexLock(&mutexList->lock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return NSTACKX_EFAILED;
    }

    list = (&mutexList->head)->next;
    // Traverse backwards from the head node to the tail node.
    do {
        temp = (ReplyCallbackNode *)(void *)list;
        list = list->next;
    } while (temp->requestId != requestId && list != &mutexList->head);
    // Remove the node from the linked list after the node is found.
    if (temp->requestId == requestId) {
        isFound = NSTACKX_TRUE;
        ListRemoveNode((List *)temp);
        mutexList->size--;
    }
    if (PthreadMutexUnlock(&mutexList->lock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
        return NSTACKX_EFAILED;
    }

    if (isFound == NSTACKX_FALSE) {
        LOGI(TAG, "find callback failed");
        return NSTACKX_EFAILED;
    }

    *node = temp;
    return NSTACKX_EOK;
}

void UrpcCallbackListDeleteAll(MutexList *mutexList)
{
    List *list = NULL;
    ReplyCallbackNode *temp = NULL;

    if (PthreadMutexLock(&mutexList->lock) != 0) {
        LOGE(TAG, "pthread mutex lock error");
        return;
    }

    // 从第一个节点向后挨个释放
    while (mutexList->head.next != &mutexList->head) {
        list = mutexList->head.next;
        ListRemoveNode(list);
        temp = (ReplyCallbackNode *)(void *)list;
        free(temp);
    }

    mutexList->size = 0;

    if (PthreadMutexUnlock(&mutexList->lock) != 0) {
        LOGE(TAG, "pthread mutex unlock error");
        return;
    }

    MutexListDestory(mutexList);
}

int32_t ReplyCallbackListInit(MutexList *mutexList)
{
    int ret;
    ret = MutexListInit(mutexList, RPC_REPLY_LIST_SIZE);
    if (ret != NSTACKX_EOK) {
        return NSTACKX_EFAILED;
    }

    return NSTACKX_EOK;
}
