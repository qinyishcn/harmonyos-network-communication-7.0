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
    bool generate_code() override;

    std::string get_head_code() const
    {
        return m_head_code_str;
    }

    std::string get_impl_code() const
    {
        return m_impl_code_str;
    }

private:
    std::string m_namespace_type_name;
    std::string m_namespace_full_name;

    std::string m_head_code_str;
    std::string m_impl_code_str;

    /* .h file */
    void generate_h(const std::shared_ptr<const ServiceDesc> service);

    void generate_unary_stub(const std::shared_ptr<const ServiceDesc> service);
    void generate_unary_service(const std::shared_ptr<const ServiceDesc> service);

    void generate_stream_stub(const std::shared_ptr<MethodDesc> method);
    void generate_stream_service(const std::shared_ptr<MethodDesc> method);

    /* .cpp file */
    void generate_cpp(const std::shared_ptr<const ServiceDesc> service);
    void generate_add_method(const std::shared_ptr<const ServiceDesc> service);
    void generate_method(const std::shared_ptr<const ServiceDesc> service,
        const std::shared_ptr<const MethodDesc> method);

    void generate_unary_stub(const std::string& service_name, const std::string& method_name,
        const std::string& req_name, const std::string& rsp_name);
    void generate_async_unary_stub_tag(const std::string& service_name, const std::string& method_name,
        const std::string& req_name);
    void generate_async_unary_stub_cq(const std::string& service_name, const std::string& method_name,
        const std::string& req_name, const std::string& rsp_name, bool multiple);
    void generate_async_unary_wrapper(const std::string& service_name, const std::string& method_name,
        const std::string& req_name, const std::string& rsp_name);
    void generate_unary_wrapper(const std::string& service_name, const std::string& method_name,
     const std::string& req_name, const std::string& rsp_name);

    void generate_client_streaming_stub(const std::string service_name, const std::string method_name,
        const std::string& req_name, const std::string& rsp_name);
    void generate_server_streaming_stub(const std::string service_name, const std::string method_name,
        const std::string& req_name, const std::string& rsp_name);
    void generate_server_streaming_cq_stub(const std::string service_name, const std::string method_name,
        const std::string& req_name, const std::string& rsp_name, bool multiple);
    void generate_bidirectional_streaming_stub(const std::string service_name, const std::string method_name,
        const std::string& req_name, const std::string& rsp_name);
    void generate_stream_stub(const std::string& service_name, const std::shared_ptr<const MethodDesc> method,
        const std::string& req_name, const std::string& rsp_name);
    void generate_client_streaming_wrapper(const std::string& service_name, const std::string& method_name,
        const std::string& req_name, const std::string& rsp_name);
    void generate_server_streaming_wrapper_callback(const std::string& service_name,
        const std::string& method_name, const std::string& rsp_name);
    void generate_server_streaming_wrapper(const std::string& service_name, const std::string& method_name,
        const std::string& req_name, const std::string& rsp_name);
    void generate_bidirectional_streaming_wrapper(const std::string& service_name, const std::string& method_name,
        const std::string& req_name, const std::string& rsp_name);
    void generate_stream_wrapper(const std::string& service_name, const std::shared_ptr<const MethodDesc> method,
        const std::string& req_name, const std::string& rsp_name);
};
}
}
#endif
