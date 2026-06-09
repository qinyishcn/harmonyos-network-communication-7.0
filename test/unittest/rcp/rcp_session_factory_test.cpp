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

#include "rcp/session.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <set>
#include <string>

using namespace testing::ext;
using namespace OHOS::NetStackExt::Rcp;

class RcpSessionFactoryTest : public testing::Test {
public:
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp();
    void TearDown();
};

void RcpSessionFactoryTest::SetUpTestCase(void)
{
}

void RcpSessionFactoryTest::TearDownTestCase(void)
{
}

void RcpSessionFactoryTest::SetUp(void)
{
}

void RcpSessionFactoryTest::TearDown(void)
{
}

/**
 * @tc.name: session_generate_id_001
 * @tc.desc: Verify SessionFactory::GenerateId produces unique session identifiers.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpSessionFactoryTest, session_generate_id_001, TestSize.Level0)
{
    std::string id1 = SessionFactory::GenerateId();
    std::string id2 = SessionFactory::GenerateId();
    EXPECT_FALSE(id1.empty());
    EXPECT_FALSE(id2.empty());
    EXPECT_NE(id1, id2);
}

/**
 * @tc.name: session_generate_id_002
 * @tc.desc: Verify SessionFactory::GenerateId returns numeric string ids.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpSessionFactoryTest, session_generate_id_002, TestSize.Level1)
{
    std::string id = SessionFactory::GenerateId();
    EXPECT_FALSE(id.empty());
    EXPECT_TRUE(std::all_of(id.begin(), id.end(), [](char c) { return std::isdigit(c) != 0; }));
}

/**
 * @tc.name: session_generate_id_003
 * @tc.desc: Verify SessionFactory::GenerateId produces distinct ids in batch.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpSessionFactoryTest, session_generate_id_003, TestSize.Level1)
{
    std::set<std::string> ids;
    for (int i = 0; i < 10; ++i) {
        ids.insert(SessionFactory::GenerateId());
    }
    EXPECT_EQ(10u, ids.size());
}
