/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef RCP_HASH_MAP_C_H
#define RCP_HASH_MAP_C_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DEFAULT_MAP_CAPACITY 16
#define MAX_MAP_CAPACITY 16384

typedef struct Rcp_HashMapEntry {
    char *key;
    void *value;
    struct Rcp_HashMapEntry *next;
} Rcp_HashMapEntry;

typedef struct Rcp_HashMap {
    Rcp_HashMapEntry **entries;
    uint32_t size;
    uint32_t capacity;
} Rcp_HashMap;

typedef struct Rcp_MapIterator {
    Rcp_HashMap *map;
    uint32_t currentIdx;
    Rcp_HashMapEntry *currentEntry;
} Rcp_MapIterator;

typedef void (*HMS_Rcp_DestroyValueFunction)(void *value);

Rcp_HashMap *HMS_Rcp_CreateMap(void);
uint32_t HMS_Rcp_PutMapEntry(Rcp_HashMap *map, const char *key, void *value);
void *HMS_Rcp_GetMapEntry(Rcp_HashMap *map, const char *key);
uint32_t HMS_Rcp_DeleteMapEntry(Rcp_HashMap *map, const char *key);
void HMS_Rcp_DestroyMap(Rcp_HashMap *map);
void HMS_Rcp_DestroyMapWithValue(Rcp_HashMap *map, HMS_Rcp_DestroyValueFunction destroyFunction);

Rcp_MapIterator *HMS_Rcp_CreateMapIterator(Rcp_HashMap *map);
void HMS_Rcp_MapIterateNext(Rcp_MapIterator *iterator);
void HMS_Rcp_DestroyMapIterator(Rcp_MapIterator *iterator);

#ifdef __cplusplus
}
#endif

#endif