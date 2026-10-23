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

#ifndef HLIST_H
#define HLIST_H

#include <stdint.h>
#include <stddef.h>

#include "utils.h"

#ifdef __cplusplus
extern "C" {
#endif

struct Hlist;

typedef struct HlistNode {
    struct HlistNode *next;
    struct HlistNode **pprev;
    struct Hlist *list;
} HlistNode;

#define HLIST_NODE_INITIALIZER \
    {                          \
        NULL, NULL, NULL       \
    }

typedef struct Hlist {
    struct HlistNode head;
    uint32_t size;
} Hlist;

#define HLIST_INIT(list_)                            \
    do {                                             \
        (list_)->head.next = NULL;                   \
        (list_)->head.pprev = &((list_)->head.next); \
        (list_)->size = 0;                           \
    } while (0)

#define HLIST_INIT_NODE(node_) \
    do {                       \
        (node_)->list = NULL;  \
        (node_)->next = NULL;  \
        (node_)->pprev = NULL; \
    } while (0)

#define HLIST_PREV(node_) ((struct HlistNode *)(void *)(node_)->pprev)
#define HLIST_EMPTY(list_) ((list_)->size == 0U)
#define HLIST_NODE_LINKED(_node) (((_node)->pprev) != NULL)
#define HLIST_FIRST(list_) ((list_)->head.next)
#define HLIST_TAIL(list_) (HLIST_EMPTY(list_) ? NULL : HLIST_PREV(&(list_)->head))

static inline void HlistAddAfter(struct Hlist *list, struct HlistNode *prev, struct HlistNode *toAdd)
{
    if (prev->next != NULL) {
        prev->next->pprev = &toAdd->next;
    } else {
        list->head.pprev = &toAdd->next;
    }

    toAdd->next = prev->next;
    toAdd->pprev = &prev->next;
    prev->next = toAdd;

    list->size++;
    toAdd->list = list;
}

static inline void HlistAddTail(struct Hlist *list, struct HlistNode *node)
{
    HLIST_INIT_NODE(node);
    HlistAddAfter(list, HLIST_PREV(&list->head), node);
}

static inline void HlistAddHead(struct Hlist *list, struct HlistNode *node)
{
    HLIST_INIT_NODE(node);
    HlistAddAfter(list, &list->head, node);
}

static inline void HlistDel(struct Hlist *list, struct HlistNode *n)
{
    if (n == HLIST_TAIL(list)) {
        list->head.pprev = n->pprev;
    }

    HLIST_PREV(n)->next = n->next;
    if (n->next != NULL) {
        n->next->pprev = n->pprev;
    }
    HLIST_INIT_NODE(n);

    list->size = (list->size != 0 ? list->size - 1 : list->size);
}

static inline void HlistDelNode(struct HlistNode *n)
{
    if (n->list != NULL) {
        HlistDel(n->list, n);
    }
}

static inline struct HlistNode *HlistPopHead(struct Hlist *list)
{
    struct HlistNode *ret = HLIST_FIRST(list);
    if (ret != NULL) {
        HlistDel(list, ret);
    }
    return ret;
}

static inline void HlistCat(struct Hlist *listDest, struct Hlist *listSrc)
{
    if (HLIST_EMPTY(listSrc)) {
        return;
    }

    struct HlistNode *tailA = HLIST_PREV(&listDest->head);
    struct HlistNode *fistB = HLIST_FIRST(listSrc);
    tailA->next = fistB;
    fistB->pprev = &tailA->next;
    listDest->head.pprev = listSrc->head.pprev;
    listDest->size += listSrc->size;
    HLIST_INIT(listSrc);
}

#define HLIST_FOR_EACH(var_, structType_, member_, hlist_)                                                            \
    for ((var_) = (HLIST_FIRST(hlist_) == NULL) ? NULL : EAT_CONTAINER_OF(HLIST_FIRST(hlist_), structType_, member_); \
         (var_) != NULL;                                                                                              \
         (var_) = ((var_)->member_.next == NULL) ? NULL                                                               \
                                                 : EAT_CONTAINER_OF((var_)->member_.next, structType_, member_))

// Uses a helper pointer |next_| to get the information of next node during iteration so that |var| can be removed from
// the list in the loop
#define HLIST_FOR_EACH_SAFE(var_, next_, structType_, member_, hlist_)                                                \
    for ((var_) = (HLIST_FIRST(hlist_) == NULL) ? NULL : EAT_CONTAINER_OF(HLIST_FIRST(hlist_), structType_, member_); \
         (var_) != NULL &&                                                                                            \
         ((next_) = ((var_)->member_.next == NULL) ? NULL                                                             \
                                                   : EAT_CONTAINER_OF((var_)->member_.next, structType_, member_),    \
         1);                                                                                                          \
         (var_) = (next_))

#define HLIST_FOR_EACH_POP(var_, structType_, member_, hlist_)                                                         \
    for ((var_) = (HLIST_FIRST(hlist_) == NULL) ? NULL : EAT_CONTAINER_OF(HlistPopHead(hlist_), structType_, member_); \
         (var_) != NULL;                                                                                               \
         (var_) = (HLIST_FIRST(hlist_) == NULL) ? NULL : EAT_CONTAINER_OF(HlistPopHead(hlist_), structType_, member_))

// Gets the next member of |var_| in the list. The caller ensures that |var_| is not NULL
#define HLIST_GET_NEXT(var_, structType_, member_) \
    (((var_)->member_.next == NULL) ? NULL : EAT_CONTAINER_OF((var_)->member_.next, structType_, member_))

#ifdef __cplusplus
}
#endif
#endif /* HLIST_H */
