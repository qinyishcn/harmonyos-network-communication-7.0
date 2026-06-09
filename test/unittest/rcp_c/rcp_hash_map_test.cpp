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

#include "rcp_hash_map.h"
#include "rcp_inner_types.h"

#include <gtest/gtest.h>

using namespace testing::ext;

class RcpCHashMapTest : public testing::Test {
public:
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp();
    void TearDown();
};

void RcpCHashMapTest::SetUpTestCase(void)
{
}

void RcpCHashMapTest::TearDownTestCase(void)
{
}

void RcpCHashMapTest::SetUp(void)
{
}

void RcpCHashMapTest::TearDown(void)
{
}

/**
 * @tc.name: hash_map_create_001
 * @tc.desc: Verify HMS_Rcp_CreateMap creates a valid hash map.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpCHashMapTest, hash_map_create_001, TestSize.Level1)
{
    Rcp_HashMap *map = HMS_Rcp_CreateMap();
    ASSERT_NE(nullptr, map);
    EXPECT_EQ(DEFAULT_MAP_CAPACITY, map->capacity);
    EXPECT_EQ(0u, map->size);
    HMS_Rcp_DestroyMap(map);
}

/**
 * @tc.name: hash_map_put_get_002
 * @tc.desc: Verify HMS_Rcp_PutMapEntry and HMS_Rcp_GetMapEntry work correctly.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpCHashMapTest, hash_map_put_get_002, TestSize.Level1)
{
    Rcp_HashMap *map = HMS_Rcp_CreateMap();
    ASSERT_NE(nullptr, map);

    int value = 42;
    uint32_t ret = HMS_Rcp_PutMapEntry(map, "key1", &value);
    EXPECT_EQ(RCP_CODE_SUCCESS, ret);

    void *got = HMS_Rcp_GetMapEntry(map, "key1");
    ASSERT_NE(nullptr, got);
    EXPECT_EQ(42, *static_cast<int *>(got));

    HMS_Rcp_DestroyMap(map);
}

/**
 * @tc.name: hash_map_put_replace_003
 * @tc.desc: Verify HMS_Rcp_PutMapEntry replaces existing entry value.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpCHashMapTest, hash_map_put_replace_003, TestSize.Level1)
{
    Rcp_HashMap *map = HMS_Rcp_CreateMap();
    ASSERT_NE(nullptr, map);

    int value1 = 10;
    int value2 = 20;
    EXPECT_EQ(RCP_CODE_SUCCESS, HMS_Rcp_PutMapEntry(map, "key", &value1));
    EXPECT_EQ(RCP_CODE_SUCCESS, HMS_Rcp_PutMapEntry(map, "key", &value2));

    void *got = HMS_Rcp_GetMapEntry(map, "key");
    ASSERT_NE(nullptr, got);
    EXPECT_EQ(20, *static_cast<int *>(got));

    HMS_Rcp_DestroyMap(map);
}

/**
 * @tc.name: hash_map_delete_004
 * @tc.desc: Verify HMS_Rcp_DeleteMapEntry removes entry from map.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpCHashMapTest, hash_map_delete_004, TestSize.Level1)
{
    Rcp_HashMap *map = HMS_Rcp_CreateMap();
    ASSERT_NE(nullptr, map);

    int value = 100;
    EXPECT_EQ(RCP_CODE_SUCCESS, HMS_Rcp_PutMapEntry(map, "delKey", &value));
    EXPECT_EQ(RCP_CODE_SUCCESS, HMS_Rcp_DeleteMapEntry(map, "delKey"));
    EXPECT_EQ(nullptr, HMS_Rcp_GetMapEntry(map, "delKey"));

    HMS_Rcp_DestroyMap(map);
}

/**
 * @tc.name: hash_map_invalid_param_005
 * @tc.desc: Verify HMS_Rcp_PutMapEntry returns error for invalid parameters.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpCHashMapTest, hash_map_invalid_param_005, TestSize.Level1)
{
    int value = 1;
    EXPECT_EQ(RCP_CODE_INVALID_PARAM, HMS_Rcp_PutMapEntry(nullptr, "key", &value));
    Rcp_HashMap *map = HMS_Rcp_CreateMap();
    ASSERT_NE(nullptr, map);
    EXPECT_EQ(RCP_CODE_INVALID_PARAM, HMS_Rcp_PutMapEntry(map, nullptr, &value));
    HMS_Rcp_DestroyMap(map);
}

/**
 * @tc.name: hash_map_iterator_006
 * @tc.desc: Verify map iterator can traverse all entries.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpCHashMapTest, hash_map_iterator_006, TestSize.Level1)
{
    Rcp_HashMap *map = HMS_Rcp_CreateMap();
    ASSERT_NE(nullptr, map);

    int val1 = 1;
    int val2 = 2;
    HMS_Rcp_PutMapEntry(map, "a", &val1);
    HMS_Rcp_PutMapEntry(map, "b", &val2);

    Rcp_MapIterator *iter = HMS_Rcp_CreateMapIterator(map);
    ASSERT_NE(nullptr, iter);

    uint32_t count = 0;
    while (iter->currentEntry != nullptr) {
        count++;
        HMS_Rcp_MapIterateNext(iter);
    }
    EXPECT_GE(count, 2u);

    HMS_Rcp_DestroyMapIterator(iter);
    HMS_Rcp_DestroyMap(map);
}
