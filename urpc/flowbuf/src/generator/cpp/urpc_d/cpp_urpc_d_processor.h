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

#ifndef CPP_URPC_D_PROCESSOR_H
#define CPP_URPC_D_PROCESSOR_H

#include <string>
#include <iostream>
#include <fstream>
#include <memory>
#include "flowbuf_processor.h"

namespace flowbuf {
namespace urpc_d {

class CppUrpcDProcessor : public FlowBufProcessor<ServiceDesc> {
public:
    explicit CppUrpcDProcessor(const std::shared_ptr<FileDesc> file_desc) : FlowBufProcessor(file_desc) {};
    bool GenerateCode() override;

    std::string GetHeadCode() const
    {
        return m_headCodeStr;
    }

    std::string GetImplCode() const
    {
        return m_implCodeStr;
    }

private:
    std::string m_namespaceTypeName;
    std::string m_namespaceFullName;

    std::string m_headCodeStr;
    std::string m_implCodeStr;

    /* .h file */
    void generate_h(const std::shared_ptr<const ServiceDesc> service);

    void GenerateUnaryStub(const std::shared_ptr<const ServiceDesc> service);
    void generate_unary_service(const std::shared_ptr<const ServiceDesc> service);

    void generate_stream_stub(const std::shared_ptr<MethodDesc> method);
    void generate_stream_service(const std::shared_ptr<MethodDesc> method);

    /* .cpp file */
    void generate_cpp(const std::shared_ptr<const ServiceDesc> service);
    void generate_add_method(const std::shared_ptr<const ServiceDesc> service);
    void generate_method(const std::shared_ptr<const ServiceDesc> service,
        const std::shared_ptr<const MethodDesc> method);

    void GenerateUnaryStub(const std::string& serviceName, const std::string& methodName,
        const std::string& reqName, const std::string& rspName);
    void GenerateAsyncUnaryStubTag(const std::string& serviceName, const std::string& methodName,
        const std::string& reqName);
    void GenerateAsyncUnaryStubCq(const std::string& serviceName, const std::string& methodName,
        const std::string& reqName, const std::string& rspName, bool multiple);
    void GenerateAsyncUnaryWrapper(const std::string& serviceName, const std::string& methodName,
        const std::string& reqName, const std::string& rspName);
    void GenerateUnaryWrapper(const std::string& serviceName, const std::string& methodName,
     const std::string& reqName, const std::string& rspName);

    void GenerateClientStreamingStub(const std::string serviceName, const std::string methodName,
        const std::string& reqName, const std::string& rspName);
    void GenerateServerStreamingStub(const std::string serviceName, const std::string methodName,
        const std::string& reqName, const std::string& rspName);
    void GenerateServerStreamingCqStub(const std::string serviceName, const std::string methodName,
        const std::string& reqName, const std::string& rspName, bool multiple);
    void GenerateBidirectionalStreamingStub(const std::string serviceName, const std::string methodName,
        const std::string& reqName, const std::string& rspName);
    void generate_stream_stub(const std::string& serviceName, const std::shared_ptr<const MethodDesc> method,
        const std::string& reqName, const std::string& rspName);
    void GenerateClientStreamingWrapper(const std::string& serviceName, const std::string& methodName,
        const std::string& reqName, const std::string& rspName);
    void GenerateServerStreamingWrapperCallback(const std::string& serviceName,
        const std::string& methodName, const std::string& rspName);
    void GenerateServerStreamingWrapper(const std::string& serviceName, const std::string& methodName,
        const std::string& reqName, const std::string& rspName);
    void GenerateBidirectionalStreamingWrapper(const std::string& serviceName, const std::string& methodName,
        const std::string& reqName, const std::string& rspName);
    void generate_stream_wrapper(const std::string& serviceName, const std::shared_ptr<const MethodDesc> method,
        const std::string& reqName, const std::string& rspName);
};
}
}
#endif
