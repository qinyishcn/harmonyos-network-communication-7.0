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

#include "rcp_error_utils.h"
#include "rcp/curl/curl_error_convertor.h"
#include "rcp/error.h"
#include "rcp_native_common_utils.h"
#include "tlv_utils.h"

#include <gtest/gtest.h>

using namespace testing::ext;
using namespace OHOS::NetStackExt;
using namespace OHOS::NetStackExt::Rcp;
using namespace OHOS::NetStackExt::CommonUtils;

class RcpUtilsTest : public testing::Test {
public:
    static void SetUpTestCase(void);
    static void TearDownTestCase(void);
    void SetUp();
    void TearDown();
};

void RcpUtilsTest::SetUpTestCase(void)
{
}

void RcpUtilsTest::TearDownTestCase(void)
{
}

void RcpUtilsTest::SetUp(void)
{
}

void RcpUtilsTest::TearDown(void)
{
}

/**
 * @tc.name: error_string_parameter_001
 * @tc.desc: Verify GetStringifiedRcpError returns correct message for Parameter error.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpUtilsTest, error_string_parameter_001, TestSize.Level1)
{
    const char *msg = GetStringifiedRcpError(Error::Parameter);
    EXPECT_STREQ("Parameter Error", msg);
}

/**
 * @tc.name: error_string_internal_002
 * @tc.desc: Verify GetStringifiedRcpError returns correct message for Internal error.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpUtilsTest, error_string_internal_002, TestSize.Level1)
{
    const char *msg = GetStringifiedRcpError(Error::Internal);
    EXPECT_STREQ("Internal Error", msg);
}

/**
 * @tc.name: error_string_unknown_003
 * @tc.desc: Verify GetStringifiedRcpError returns Unknown Error for invalid code.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpUtilsTest, error_string_unknown_003, TestSize.Level1)
{
    const char *msg = GetStringifiedRcpError(static_cast<Error>(999999999));
    EXPECT_STREQ("Unknown Error", msg);
}

/**
 * @tc.name: is_rcp_code_valid_004
 * @tc.desc: Verify IsRcpCode identifies valid RCP error codes.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpUtilsTest, is_rcp_code_valid_004, TestSize.Level1)
{
    EXPECT_TRUE(IsRcpCode(Error::Parameter));
    EXPECT_TRUE(IsRcpCode(Error::SessionClosed));
    EXPECT_FALSE(IsRcpCode(999999999));
}

/**
 * @tc.name: curl_error_convert_ok_005
 * @tc.desc: Verify CurlErrorConvertor keeps CURLE_OK unchanged.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpUtilsTest, curl_error_convert_ok_005, TestSize.Level1)
{
    EXPECT_EQ(0u, CurlErrorConvertor::ConvertErrorCode(0));
}

/**
 * @tc.name: curl_error_string_rcp_006
 * @tc.desc: Verify CurlErrorConvertor returns RCP error string for known code.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpUtilsTest, curl_error_string_rcp_006, TestSize.Level1)
{
    std::string msg = CurlErrorConvertor::GetErrorString(Error::RequestIsCanceled);
    EXPECT_EQ("Request is canceled", msg);
}

/**
 * @tc.name: common_utils_start_with_007
 * @tc.desc: Verify StartWith matches string prefix correctly.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpUtilsTest, common_utils_start_with_007, TestSize.Level1)
{
    EXPECT_TRUE(StartWith("https://example.com/path", "https://"));
    EXPECT_FALSE(StartWith("http://example.com", "https://"));
    EXPECT_FALSE(StartWith("ab", "abc"));
}

/**
 * @tc.name: tlv_encode_invalid_param_008
 * @tc.desc: Verify TlvUtils::Encode returns error when data buffer is null.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpUtilsTest, tlv_encode_invalid_param_008, TestSize.Level1)
{
    DfxMessage msg;
    msg.requestId_ = "test-request-id";
    uint32_t dataSize = 0;
    uint32_t ret = TlvUtils::Encode(msg, nullptr, dataSize);
    EXPECT_EQ(TLV_ERR_INVALID_PARA, ret);
}

/**
 * @tc.name: tlv_encode_success_009
 * @tc.desc: Verify TlvUtils::Encode succeeds with valid buffer.
 * @tc.type: FUNC
 * @tc.require: issueI00001
 */
HWTEST_F(RcpUtilsTest, tlv_encode_success_009, TestSize.Level1)
{
    DfxMessage msg;
    msg.requestId_ = "req-001";
    msg.requestUrl_ = "https://example.com";
    msg.requestMethod_ = "GET";
    uint8_t buffer[4096] = {};
    uint32_t dataSize = 0;
    uint32_t ret = TlvUtils::Encode(msg, buffer, dataSize);
    EXPECT_EQ(TLV_OK, ret);
    EXPECT_GT(dataSize, 0u);
}
