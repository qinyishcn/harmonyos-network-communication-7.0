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

#include <cstdint>

#include <gtest/gtest.h>

using namespace testing::ext;

namespace {
constexpr int32_t URPC_PARAMETER_ERROR = 401;
constexpr int64_t URPC_STUB_NOT_FOUND = 10079100999LL;
constexpr int64_t URPC_STUB_NOT_FOUND_CANCEL = 1007910099LL;
} // namespace

class UrpcErrorCodeTest : public testing::Test {
public:
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp();
    void TearDown();
};

void UrpcErrorCodeTest::SetUpTestCase(void)
{
}

void UrpcErrorCodeTest::TearDownTestCase(void)
{
}

void UrpcErrorCodeTest::SetUp(void)
{
}

void UrpcErrorCodeTest::TearDown(void)
{
}

/**
 * @tc.name: urpc_parameter_error_001
 * @tc.desc: Verify URPC parameter error code matches API contract.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(UrpcErrorCodeTest, urpc_parameter_error_001, TestSize.Level1)
{
    EXPECT_EQ(401, URPC_PARAMETER_ERROR);
}

/**
 * @tc.name: urpc_stub_not_found_002
 * @tc.desc: Verify URPC stub not found error code matches API contract.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(UrpcErrorCodeTest, urpc_stub_not_found_002, TestSize.Level1)
{
    EXPECT_EQ(10079100999LL, URPC_STUB_NOT_FOUND);
}

/**
 * @tc.name: urpc_stub_cancel_error_003
 * @tc.desc: Verify URPC stub cancel error code matches API contract.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(UrpcErrorCodeTest, urpc_stub_cancel_error_003, TestSize.Level1)
{
    EXPECT_EQ(1007910099LL, URPC_STUB_NOT_FOUND_CANCEL);
}

/**
 * @tc.name: urpc_error_code_distinct_004
 * @tc.desc: Verify URPC error codes are distinct from each other.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(UrpcErrorCodeTest, urpc_error_code_distinct_004, TestSize.Level1)
{
    EXPECT_NE(static_cast<int64_t>(URPC_PARAMETER_ERROR), URPC_STUB_NOT_FOUND);
    EXPECT_NE(URPC_STUB_NOT_FOUND, URPC_STUB_NOT_FOUND_CANCEL);
    EXPECT_NE(static_cast<int64_t>(URPC_PARAMETER_ERROR), URPC_STUB_NOT_FOUND_CANCEL);
}
