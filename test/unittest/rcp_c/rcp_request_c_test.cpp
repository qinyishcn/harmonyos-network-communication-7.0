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

#include "rcp.h"
#include "rcp_inner_types.h"

#include <gtest/gtest.h>
#include <cstring>

using namespace testing::ext;

class RcpCRequestTest : public testing::Test {
public:
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp();
    void TearDown();
};

void RcpCRequestTest::SetUpTestCase(void)
{
}

void RcpCRequestTest::TearDownTestCase(void)
{
}

void RcpCRequestTest::SetUp(void)
{
}

void RcpCRequestTest::TearDown(void)
{
}

/**
 * @tc.name: request_create_null_url_001
 * @tc.desc: Verify HMS_Rcp_CreateRequest returns null for null URL.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpCRequestTest, request_create_null_url_001, TestSize.Level1)
{
    Rcp_Request *request = HMS_Rcp_CreateRequest(nullptr);
    EXPECT_EQ(nullptr, request);
}

/**
 * @tc.name: request_create_valid_url_002
 * @tc.desc: Verify HMS_Rcp_CreateRequest creates request with valid URL.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpCRequestTest, request_create_valid_url_002, TestSize.Level1)
{
    const char *url = "https://example.com/api";
    Rcp_Request *request = HMS_Rcp_CreateRequest(url);
    ASSERT_NE(nullptr, request);
    EXPECT_STREQ(url, request->url);
    EXPECT_STREQ(RCP_METHOD_GET, request->method);
    EXPECT_GT(strlen(request->id), 0u);
    HMS_Rcp_DestroyRequest(request);
}

/**
 * @tc.name: request_create_unique_id_003
 * @tc.desc: Verify HMS_Rcp_CreateRequest generates unique request ids.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpCRequestTest, request_create_unique_id_003, TestSize.Level1)
{
    Rcp_Request *request1 = HMS_Rcp_CreateRequest("https://example.com/a");
    Rcp_Request *request2 = HMS_Rcp_CreateRequest("https://example.com/b");
    ASSERT_NE(nullptr, request1);
    ASSERT_NE(nullptr, request2);
    EXPECT_STRNE(request1->id, request2->id);
    HMS_Rcp_DestroyRequest(request1);
    HMS_Rcp_DestroyRequest(request2);
}

/**
 * @tc.name: request_destroy_null_004
 * @tc.desc: Verify HMS_Rcp_DestroyRequest handles null pointer safely.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpCRequestTest, request_destroy_null_004, TestSize.Level1)
{
    HMS_Rcp_DestroyRequest(nullptr);
    SUCCEED();
}

/**
 * @tc.name: session_close_null_005
 * @tc.desc: Verify HMS_Rcp_CloseSession returns error for null session pointer.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpCRequestTest, session_close_null_005, TestSize.Level1)
{
    uint32_t ret = HMS_Rcp_CloseSession(nullptr);
    EXPECT_EQ(RCP_CODE_SESSION_CLOSED_OR_INVALID, ret);
}
