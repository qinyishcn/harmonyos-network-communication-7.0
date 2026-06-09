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

#include "rcp/request.h"

#include <gtest/gtest.h>

using namespace testing::ext;
using namespace OHOS::NetStackExt::Rcp;

class RcpRequestTest : public testing::Test {
public:
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp();
    void TearDown();
};

void RcpRequestTest::SetUpTestCase(void)
{
}

void RcpRequestTest::TearDownTestCase(void)
{
}

void RcpRequestTest::SetUp(void)
{
}

void RcpRequestTest::TearDown(void)
{
}

/**
 * @tc.name: request_default_method_001
 * @tc.desc: Verify Request default HTTP method is GET.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpRequestTest, request_default_method_001, TestSize.Level1)
{
    auto request = std::make_shared<Request>("https://example.com");
    EXPECT_EQ("GET", request->GetMethod());
}

/**
 * @tc.name: request_set_method_002
 * @tc.desc: Verify Request SetMethod updates HTTP method.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpRequestTest, request_set_method_002, TestSize.Level1)
{
    auto request = std::make_shared<Request>("https://example.com");
    request->SetMethod("POST");
    EXPECT_EQ("POST", request->GetMethod());
}

/**
 * @tc.name: request_set_url_003
 * @tc.desc: Verify Request SetUrl updates request URL.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpRequestTest, request_set_url_003, TestSize.Level1)
{
    auto request = std::make_shared<Request>("https://example.com");
    request->SetUrl("https://openharmony.cn/api");
    EXPECT_EQ("https://openharmony.cn/api", request->GetUrl());
}

/**
 * @tc.name: request_add_header_004
 * @tc.desc: Verify Request AddHeader adds header field.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpRequestTest, request_add_header_004, TestSize.Level1)
{
    auto request = std::make_shared<Request>("https://example.com");
    request->AddHeader("Content-Type", "application/json");
    auto headers = request->GetHeaders();
    ASSERT_NE(nullptr, headers);
    EXPECT_FALSE(headers->empty());
}

/**
 * @tc.name: request_generate_id_005
 * @tc.desc: Verify Request::GenerateId produces unique identifiers.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpRequestTest, request_generate_id_005, TestSize.Level1)
{
    std::string id1 = Request::GenerateId();
    std::string id2 = Request::GenerateId();
    EXPECT_FALSE(id1.empty());
    EXPECT_FALSE(id2.empty());
    EXPECT_NE(id1, id2);
}

/**
 * @tc.name: request_get_id_006
 * @tc.desc: Verify Request GetId returns assigned identifier.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpRequestTest, request_get_id_006, TestSize.Level1)
{
    auto request = std::make_shared<Request>("req-test-id", "https://example.com");
    EXPECT_EQ("req-test-id", request->GetId());
}
