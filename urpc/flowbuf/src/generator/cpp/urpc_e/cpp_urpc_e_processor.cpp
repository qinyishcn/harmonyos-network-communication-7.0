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

#include "cpp_common.h"
#include "flowbuf_common.h"
#include "cpp_urpc_e_processor.h"


using namespace std;
namespace flowbuf {
namespace urpc_e {

bool CppUrpcEProcessor::generate_code()
{
    std::string package_name = m_file->get_package();
    m_namespace_type_name = CppCommon::get_typename(package_name);
    m_namespace_full_name = CppCommon::get_namespace(package_name);

    for (uint32_t i = 0; i < m_file->service_count(); i++) {
        shared_ptr<ServiceDesc> service = m_file->lookup_service(i);
        generate_h(service);
        generate_cpp(service);
        if (m_err) {
            break;
        }
    }

    return !m_err;
}

void CppUrpcEProcessor::generate_stream_stub(const shared_ptr<MethodDesc> method)
{
    bool client_s = method->is_stream(MethodDesc::TYPE_REQUEST);
    bool server_s = method->is_stream(MethodDesc::TYPE_REPLY);
    string rsp_name = CppCommon::get_service_reply_type(method);
    string method_name = method->get_name();
    string req_name = CppCommon::get_service_request_type(method);
    if (!client_s && server_s) {
        m_head_code_str += "        ::urpc::ClientStreamReader<" +  rsp_name + "> *" + method_name +
            "(" + req_name + " *req);\n";
        m_head_code_str += "        ::urpc::ClientStreamReader<" + rsp_name + "> *" + method_name +
            "(" + req_name + " *req, ::urpc::MessageOption &option);\n";
    }
}

void CppUrpcEProcessor::generate_unary_stub(const shared_ptr<const ServiceDesc> service)
{
    m_head_code_str += "    class Stub final : public ::urpc::internal::StubInterface {\n";
    m_head_code_str += "    public:\n";
    m_head_code_str += "        Stub(::urpc::Session *s) : StubInterface(s) {}\n";
    m_head_code_str += "        Stub(::urpc::Session *s, ::urpc::StubOption &option) : StubInterface(s, option) {}\n\n";

    for (uint32_t i = 0; i < service->method_count(); i++) {
        shared_ptr<MethodDesc> method = service->lookup_method(i);
        if (method->is_stream(MethodDesc::TYPE_REQUEST) || method->is_stream(MethodDesc::TYPE_REPLY)) {
            generate_stream_stub(method);
            continue;
        }
        string request_type = CppCommon::get_service_request_type(method);
        string reply_type =  CppCommon::get_service_reply_type(method);
        string method_name = method->get_name();
        m_head_code_str += "        ::urpc::Status " + method_name + "(" +
            request_type + " *req, " + reply_type + " **rsp);\n";
        m_head_code_str += "        ::urpc::Status " + method_name + "(" +
            request_type + " *req, " + reply_type + " **rsp, ::urpc::MessageOption &option);\n";
        m_head_code_str += "        ::urpc::Status Async" + method_name + "(" +
            request_type + " *req, ::urpc::AsyncClientUnaryTag *tag);\n";
        m_head_code_str += "        ::urpc::Status Async" + method_name + "(" +
            request_type + " *req, ::urpc::AsyncClientUnaryTag *tag, ::urpc::MessageOption &option);\n";

        m_head_code_str += "        ::urpc::Status Async" + method_name + "(" +
            request_type + " *req, " + reply_type + " **rsp, " +
            "::urpc::CompletionQueue *cq, void *user_ctx, ::urpc::Status *status);\n";

        m_head_code_str += "        ::urpc::Status Async" + method_name + "(" +
            request_type + " *req, " + reply_type + " **rsp, " +
            "::urpc::CompletionQueue *cq, void *user_ctx, ::urpc::Status *status, ::urpc::MessageOption &option);\n";
        m_head_code_str += "\n";
    }
    m_head_code_str += "    };\n\n";
}

void CppUrpcEProcessor::generate_stream_service(const shared_ptr<MethodDesc> method)
{
    bool client_s = method->is_stream(MethodDesc::TYPE_REQUEST);
    bool server_s = method->is_stream(MethodDesc::TYPE_REPLY);
    if (!client_s && server_s) {
        m_head_code_str += "        virtual ::urpc::Status " + method->get_name() + "(" +
            CppCommon::get_service_request_type(method) + " *req, ::urpc::ServerStreamWriter<" +
            CppCommon::get_service_reply_type(method) + "> *writer) = 0;\n";
    }
}

void CppUrpcEProcessor::generate_unary_service(const shared_ptr<const ServiceDesc> service)
{
    m_head_code_str += "    class Service : public ::urpc::Service {\n";
    m_head_code_str += "    public:\n";
    m_head_code_str += "        virtual ~Service();\n";
    m_head_code_str += "        Service();\n";
    m_head_code_str += "        Service(::urpc::ServiceOption &option);\n";
    std::string wrapper = "";

    for (uint32_t i = 0; i < service->method_count(); i++) {
        shared_ptr<MethodDesc> method = service->lookup_method(i);
        if (method->is_async()) {
            m_head_code_str += "        virtual ::urpc::Status " + method->get_name() + "(" +
                CppCommon::get_service_request_type(method) + " *req, ::urpc::AsyncServerUnaryWriter<" +
                CppCommon::get_service_reply_type(method) + "> *writer) = 0;\n";
            wrapper += "void " + m_namespace_type_name + "_" + service->get_name() + "_" + method->get_name() +
                "Wrapper(urpc_sge_t *req, uint32_t req_sge_num, void *arg, void *ctx, uint64_t qh);\n";
        } else if (method->is_stream(MethodDesc::TYPE_REQUEST) || method->is_stream(MethodDesc::TYPE_REPLY)) {
            generate_stream_service(method);
            wrapper += "void " + m_namespace_type_name + "_" + service->get_name() + "_" + method->get_name() +
                "Wrapper(urpc_sge_t *req, uint32_t req_sge_num, void *arg, void *ctx, uint64_t qh);\n";
        } else {
            m_head_code_str += "        virtual ::urpc::Status " + method->get_name() + "(" +
                CppCommon::get_service_request_type(method) + " *req, " +
                CppCommon::get_service_reply_type(method) + " **rsp) = 0;\n";
            wrapper += "void " + m_namespace_type_name + "_" + service->get_name() + "_" + method->get_name() +
                "Wrapper(urpc_sge_t *req, uint32_t req_sge_num, void *ctx, urpc_sge_t **rsp, uint32_t *rsp_sge_num);\n";
        }
    }
    m_head_code_str += "    };\n};\n\n";

    m_head_code_str += "#ifdef __cplusplus\n"
        "extern \"C\" {\n"
        "#endif\n";
    m_head_code_str += wrapper;
    m_head_code_str += "#ifdef __cplusplus\n"
        "}\n"
        "#endif\n";
}

void CppUrpcEProcessor::generate_h(const shared_ptr<const ServiceDesc> service)
{
    std::string service_name = service->get_name();
    m_head_code_str += "class " + service_name + " final {\n";
    m_head_code_str += "public:\n";
    generate_unary_stub(service);
    generate_unary_service(service);
    m_head_code_str += "\n";
}

void CppUrpcEProcessor::generate_async_unary_stub_tag(const std::string& service_name, const std::string& method_name,
    const std::string& req_name)
{
    std::string async_unary_stub_tag_start = R"({
    if (tag == nullptr) {
        ::urpc::internal::CHelper::LogWarn((char *) "Tag is nullptr.");
        return ::urpc::Status(-EINVAL);
    }
    ::urpc::internal::AsyncClientUnaryTagInterface *tag_ = (::urpc::internal::AsyncClientUnaryTagInterface *)tag;
)";
    std::string async_unary_stub_tag_end = R"(    return ::urpc::Status(status);
}

)";
    m_impl_code_str += "::urpc::Status " + service_name + "::Stub::Async" + method_name + "(" +
        req_name + " *req, ::urpc::AsyncClientUnaryTag *tag)\n";
    m_impl_code_str += async_unary_stub_tag_start;
    m_impl_code_str += "    ::urpc::MessageOption option(option_);\n";
    m_impl_code_str += "    std::string name = \"" + m_namespace_full_name + "::" + service_name + "::" + method_name
        + "\";\n";
    m_impl_code_str += "    int32_t status = tag_->AsyncStubMethod(s_, name.c_str(), req, option);\n";
    m_impl_code_str += async_unary_stub_tag_end;

    m_impl_code_str += "::urpc::Status " + service_name + "::Stub::Async" + method_name + "(" +
        req_name + " *req, ::urpc::AsyncClientUnaryTag *tag, ::urpc::MessageOption &option)\n";
    m_impl_code_str += async_unary_stub_tag_start;
    m_impl_code_str += "    std::string name = \"" + m_namespace_full_name + "::" + service_name + "::" + method_name
        + "\";\n";
    m_impl_code_str += "    int32_t status = tag_->AsyncStubMethod(s_, name.c_str(), req, option);\n";
    m_impl_code_str += async_unary_stub_tag_end;
}

void CppUrpcEProcessor::generate_async_unary_stub_cq(const std::string& service_name, const std::string& method_name,
    const std::string& req_name, const std::string& rsp_name, bool multiple)
{
    std::string cq_str = multiple ? "MultipleCompletionQueue" : "CompletionQueue";
    std::string async_unary_stub_cq_start = R"({
    if (cq == nullptr) {
        ::urpc::internal::CHelper::LogWarn((char *) "CQ is nullptr.");
        return ::urpc::Status(-EINVAL);
    }
    ::urpc::internal::CompletionQueueInterface *cq_ = (::urpc::internal::CompletionQueueInterface *)cq;
    ::urpc::internal::RequestInfo req_info = {0};
    req_info.deserialize_ptr = new ::urpc::internal::WrapperDeserialize<)" + rsp_name + R"(>();
    req_info.response_ptr = (::urpc::internal::GenericDeserialize **)rsp;
    req_info.status_ptr = user_status;
    req_info.user_ctx = user_ctx;
)";
    std::string async_unary_stub_cq_end = R"(    return ::urpc::Status(status);
}

)";
    m_impl_code_str += "::urpc::Status " + service_name + "::Stub::Async" + method_name + "(" +
        req_name + " *req, " + rsp_name + " **rsp, " +
        "::urpc::" + cq_str + " *cq, void *user_ctx, ::urpc::Status *user_status)\n";
    m_impl_code_str += async_unary_stub_cq_start;
    m_impl_code_str += "    ::urpc::MessageOption option(option_);\n";
    m_impl_code_str += "    int32_t status = cq_->AsyncStubMethod(s_, \"" +
        m_namespace_full_name + "::" + service_name + "::" + method_name + "\", req, req_info, option);\n";
    m_impl_code_str += async_unary_stub_cq_end;

    m_impl_code_str += "::urpc::Status " + service_name + "::Stub::Async" + method_name + "(" +
        req_name + " *req, " + rsp_name + " **rsp, " +
        "::urpc::" + cq_str + " *cq, void *user_ctx, ::urpc::Status *user_status, ::urpc::MessageOption &option)\n";
    m_impl_code_str += async_unary_stub_cq_start;

    m_impl_code_str += "    option.set_user_ops(this->option_.get_user_ops());\n";
    m_impl_code_str += "    int32_t status = cq_->AsyncStubMethod(s_, \"" +
        m_namespace_full_name + "::" + service_name + "::" + method_name + "\", req, req_info, option);\n";
    m_impl_code_str += async_unary_stub_cq_end;
}


void CppUrpcEProcessor::generate_unary_stub(const std::string& service_name, const std::string& method_name,
    const std::string& req_name, const std::string& rsp_name)
{
    generate_common_unary_stub(service_name, method_name, req_name, rsp_name, false);
    generate_common_unary_stub(service_name, method_name, req_name, rsp_name, true);
}

void CppUrpcEProcessor::generate_client_streaming_stub(const std::string service_name,
    const std::string method_name, const std::string& req_name, const std::string& rsp_name)
{
    (void)service_name;
    (void)method_name;
    (void)req_name;
    (void)rsp_name;
}

void CppUrpcEProcessor::generate_server_streaming_stub(const std::string service_name,
    const std::string method_name, const std::string& req_name, const std::string& rsp_name)
{
    std::string head;
    std::string head_op;
    std::string tail;
    std::string full_name = m_namespace_full_name + "::" + service_name + "::" + method_name;
    head += "::urpc::ClientStreamReader<"  + rsp_name + "> *" + service_name + "::Stub::" + method_name + "(" +
        req_name + " *req)\n";
    head += "{\n";
    head += "    ::urpc::MessageOption option(option_);\n";

    head_op += "::urpc::ClientStreamReader<"  + rsp_name + "> *" + service_name + "::Stub::" + method_name + "("
        + req_name + " *req, ::urpc::MessageOption &option)\n";
    head_op += "{\n";

    tail += "    std::string name = \"" + full_name + "\";";
    tail += R"(
    int32_t status;

    if (req == nullptr) {
        ::urpc::internal::CHelper::LogWarn((char *) "Request is nullptr.");
        return nullptr;
    }
    )";

    tail += "::urpc::ClientStreamReader<"  + rsp_name + "> *reader = ::urpc::internal::ClientStreamReaderBuilder<" +
        rsp_name + ">::Create(s_, req);\n";
    tail += "    urpc_ext_async_cb_t req_cb = ::urpc::StreamReaderReqCb;\n";
    tail += "    reader->GetTrigger()->AddRef();\n";
    tail += "    status = ::urpc::StreamStubMethod(";
    tail += "s_, name.c_str(), req, req_cb, reader->GetTrigger(), option);\n";
    tail += "    if (status < 0) {\n";
    tail += "        reader->GetTrigger()->RemoveRef();\n";
    tail += "        delete reader;\n";
    tail += "        ::urpc::internal::CHelper::LogWarn((char *) \"Error status in StreamStubMethod.\");\n";
    tail += "        return nullptr;\n";
    tail += "    }\n\n";
    tail += "    return reader;\n";
    tail += "}\n";

    m_impl_code_str += head + tail + "\n";
    m_impl_code_str += head_op + tail + "\n";
}

void CppUrpcEProcessor::generate_bidirectional_streaming_stub(const std::string service_name,
    const std::string method_name, const std::string& req_name, const std::string& rsp_name)
{
    (void)service_name;
    (void)method_name;
    (void)req_name;
    (void)rsp_name;
}

void CppUrpcEProcessor::generate_stream_stub(const std::string& service_name,
    const shared_ptr<const MethodDesc> method, const std::string& req_name, const std::string& rsp_name)
{
    bool client_s = method->is_stream(MethodDesc::TYPE_REQUEST);
    bool server_s = method->is_stream(MethodDesc::TYPE_REPLY);
    if (client_s && !server_s) {
        generate_client_streaming_stub(service_name, method->get_name(), req_name, rsp_name);
    } else if (!client_s && server_s) {
        generate_server_streaming_stub(service_name, method->get_name(), req_name, rsp_name);
    } else if (client_s && server_s) {
        generate_bidirectional_streaming_stub(service_name, method->get_name(), req_name, rsp_name);
    }
}

void CppUrpcEProcessor::generate_async_unary_wrapper(const std::string& service_name,
    const std::string& method_name, const std::string& req_name, const std::string& rsp_name)
{
    m_impl_code_str += "extern \"C\" void " + m_namespace_type_name + "_" + service_name + "_" + method_name +
        "Wrapper(urpc_sge_t *req, uint32_t req_sge_num, void *arg, void *ctx)\n";
    m_impl_code_str += "{\n";
    m_impl_code_str += "    " + service_name + "::Service *service = (" + service_name + "::Service *)arg;\n";
    m_impl_code_str += "\n";
    m_impl_code_str += "    std::string name = \"" + m_namespace_full_name + "::" + service_name + "::" + method_name
        + "\";\n";
    m_impl_code_str += "    flowbuf_sge_t req_sge[URPC_SGE_NUM] = {0};\n";
    m_impl_code_str += "    urpc_sgl_t req_sgl = {.sge = req_sge, .sge_num = req_sge_num};\n";
    m_impl_code_str += "    for (uint32_t i = 0; i < req_sgl.sge_num; i++) {\n";
    m_impl_code_str += "        req_sgl.sge[i].addr = req[i].addr;\n";
    m_impl_code_str += "        req_sgl.sge[i].length = req[i].length;\n";
    m_impl_code_str += "        req_sgl.sge[i].flag = req[i].flag;\n";
    m_impl_code_str += "    }\n";
    m_impl_code_str += "    ::urpc::internal::CHelper::FreeSge(req);\n";
    m_impl_code_str += "    req_sgl.sge[0].addr += urpc_hdr_size_get(URPC_REQ, 0) +"
        " urpc_ext_hdr_size_get(URPC_REQ, FUNC_DEF_GENERAL, 0);\n";
    m_impl_code_str += "    req_sgl.sge[0].length -= urpc_hdr_size_get(URPC_REQ, 0) +"
        " urpc_ext_hdr_size_get(URPC_REQ, FUNC_DEF_GENERAL, 0);\n";
    m_impl_code_str += "    " + req_name + "*r = " + req_name + "::deserialize(&req_sgl);\n";
    m_impl_code_str += "    if (r == nullptr) {\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::FreeSglAddr(&req_sgl);\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to deserialize " + req_name;
    m_impl_code_str += " in [" + service_name + "::" + method_name + "].\");\n";
    m_impl_code_str += "        return;\n";
    m_impl_code_str += "    }\n\n";
    m_impl_code_str += "    ::urpc::AsyncServerUnaryWriter<" + rsp_name +
        "> *writer = ::urpc::internal::AsyncServerUnaryWriterBuilder<" + rsp_name + ">::Create(ctx, name, option);\n";
    m_impl_code_str += "    if (writer == nullptr) {\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::FreeSglAddr(&req_sgl);\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to create writer";
    m_impl_code_str += " in [" + service_name + "::" + method_name + "].\");\n";
    m_impl_code_str += "        return;\n";
    m_impl_code_str += "    }\n";
    m_impl_code_str += "    service->" + method_name + "(r, writer);\n";
    m_impl_code_str += "}\n\n";
}

void CppUrpcEProcessor::generate_client_streaming_wrapper(const std::string& service_name,
    const std::string& method_name, const std::string& req_name, const std::string& rsp_name)
{
    (void)req_name;
    (void)rsp_name;
    m_impl_code_str += "extern \"C\" void " + m_namespace_type_name + "_" + service_name + "_" + method_name +
        "Wrapper(urpc_sge_t *req, uint32_t req_sge_num, void *ctx, urpc_sge_t **rsp, uint32_t *rsp_sge_num)\n";
    m_impl_code_str += "{\n";
    m_impl_code_str += "}\n\n";
}

void CppUrpcEProcessor::generate_server_streaming_wrapper(const std::string& service_name,
    const std::string& method_name, const std::string& req_name, const std::string& rsp_name)
{
    m_impl_code_str += "extern \"C\" void " + m_namespace_type_name + "_" + service_name + "_" + method_name +
        "Wrapper(urpc_sge_t *req, uint32_t req_sge_num, void *arg, void *ctx, uint64_t qh)\n";
    m_impl_code_str += "{\n";
    m_impl_code_str += "    " + service_name + "::Service *service = (" + service_name + "::Service *)arg;\n";
    m_impl_code_str += "    ::urpc::ServerStreamWriter<" + rsp_name + "> *writer = nullptr;\n";
    m_impl_code_str += "    flowbuf_sge_t req_sge[URPC_SGE_NUM] = {0};\n";
    m_impl_code_str += "    urpc_sgl_t req_sgl = {.sge = req_sge, .sge_num = req_sge_num};\n";
    m_impl_code_str += "    for (uint32_t i = 0; i < req_sgl.sge_num; i++) {\n";
    m_impl_code_str += "        req_sgl.sge[i].addr = req[i].addr;\n";
    m_impl_code_str += "        req_sgl.sge[i].length = req[i].length;\n";
    m_impl_code_str += "        req_sgl.sge[i].flag = req[i].flag;\n";
    m_impl_code_str += "    }\n";
    m_impl_code_str += "    ::urpc::internal::CHelper::FreeSge(req);\n";
    m_impl_code_str += "    req_sgl.sge[0].addr += urpc_hdr_size_get(URPC_REQ, 0) +"
        " urpc_ext_hdr_size_get(URPC_REQ, FUNC_DEF_GENERAL, 0);\n";
    m_impl_code_str += "    req_sgl.sge[0].length -= urpc_hdr_size_get(URPC_REQ, 0) +"
        " urpc_ext_hdr_size_get(URPC_REQ, FUNC_DEF_GENERAL, 0);\n";
    m_impl_code_str += "    " + req_name + " *r = " + req_name + "::deserialize(&req_sgl);\n";
    m_impl_code_str += "    if (r == nullptr) {\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::FreeSglAddr(&req_sgl);\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to deserialize " + req_name;
    m_impl_code_str += " in [" + service_name + "::" + method_name + "].\");\n";
    m_impl_code_str += "        return;\n";
    m_impl_code_str += "    }\n\n";
    m_impl_code_str += "    std::string name = \"" + m_namespace_full_name + "::" + service_name + "::" +
        method_name + "\";\n";
    m_impl_code_str += "    writer = ::urpc::internal::ServerStreamWriterBuilder<" + rsp_name + ">::Create(ctx, qh);\n";
    m_impl_code_str += "    if (writer == nullptr) {\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::FreeSglAddr(&req_sgl);\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to create writer";
    m_impl_code_str += " in [" + service_name + "::" + method_name + "].\");\n";
    m_impl_code_str += "        return;\n";
    m_impl_code_str += "    }\n";
    m_impl_code_str += "    service->" + method_name + "(r, writer);\n";
    m_impl_code_str += "}\n\n";
}

void CppUrpcEProcessor::generate_bidirectional_streaming_wrapper(const std::string& service_name,
    const std::string& method_name, const std::string& req_name, const std::string& rsp_name)
{
    (void)req_name;
    (void)rsp_name;
    m_impl_code_str += "extern \"C\" void " + m_namespace_type_name + "_" + service_name + "_" + method_name +
        "Wrapper(urpc_sge_t *req, uint32_t req_sge_num, void *ctx, urpc_sge_t **rsp, uint32_t *rsp_sge_num)\n";
    m_impl_code_str += "{\n";
    m_impl_code_str += "}\n\n";
}

void CppUrpcEProcessor::generate_stream_wrapper(const std::string& service_name,
    const shared_ptr<const MethodDesc> method, const std::string& req_name, const std::string& rsp_name)
{
    bool client_s = method->is_stream(MethodDesc::TYPE_REQUEST);
    bool server_s = method->is_stream(MethodDesc::TYPE_REPLY);
    if (client_s && !server_s) {
        generate_client_streaming_wrapper(service_name, method->get_name(), req_name, rsp_name);
    } else if (!client_s && server_s) {
        generate_server_streaming_wrapper(service_name, method->get_name(), req_name, rsp_name);
    } else if (client_s && server_s) {
        generate_bidirectional_streaming_wrapper(service_name, method->get_name(), req_name, rsp_name);
    }
}

void CppUrpcEProcessor::generate_unary_wrapper(const std::string& service_name,
    const std::string& method_name, const std::string& req_name, const std::string& rsp_name)
{
    m_impl_code_str += "extern \"C\" void " + m_namespace_type_name + "_" + service_name + "_" + method_name +
        "Wrapper(urpc_sge_t *req, uint32_t req_sge_num, void *ctx, urpc_sge_t **rsp, uint32_t *rsp_sge_num)\n";
    m_impl_code_str += "{\n";
    m_impl_code_str += "    " + service_name + "::Service *service = (" + service_name;
    m_impl_code_str += "::Service *)ctx;\n\n";
    m_impl_code_str += "    flowbuf_sge_t req_sge[URPC_SGE_NUM];\n";
    m_impl_code_str += "    urpc_sgl_t req_sgl = {.sge = req_sge, .sge_num = req_sge_num};\n";
    m_impl_code_str += "    for (uint32_t i = 0; i < req_sgl.sge_num; i++) {\n";
    m_impl_code_str += "        req_sgl.sge[i].addr = req[i].addr;\n";
    m_impl_code_str += "        req_sgl.sge[i].length = req[i].length;\n";
    m_impl_code_str += "        req_sgl.sge[i].flag = req[i].flag;\n";
    m_impl_code_str += "    }\n";
    m_impl_code_str += "    ::urpc::internal::CHelper::FreeSge(req);\n\n";
    m_impl_code_str += "    req_sgl.sge[0].addr += urpc_hdr_size_get(URPC_REQ, 0) +"
        " urpc_ext_hdr_size_get(URPC_REQ, FUNC_DEF_GENERAL, 0);\n";
    m_impl_code_str += "    req_sgl.sge[0].length -= urpc_hdr_size_get(URPC_REQ, 0) +"
        " urpc_ext_hdr_size_get(URPC_REQ, FUNC_DEF_GENERAL, 0);\n";
    m_impl_code_str += "    " + req_name + " *r = " + req_name + "::deserialize(&req_sgl);\n";
    m_impl_code_str += "    if (r == nullptr) {\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::FreeSglAddr(&req_sgl);\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to deserialize " + req_name;
    m_impl_code_str += " in [" + service_name + "::" + method_name + "].\");\n";
    m_impl_code_str += "        *rsp = nullptr;\n";
    m_impl_code_str += "        *rsp_sge_num = 0;\n";
    m_impl_code_str += "        return;\n";
    m_impl_code_str += "    }\n\n";
    m_impl_code_str += "    " + rsp_name + " *rsp_ = nullptr;\n";
    m_impl_code_str += "    ::urpc::Status status = service->" + method_name + "(r, &rsp_);\n";
    m_impl_code_str += "    if (!status.ok() || rsp_ == nullptr) {\n";
    m_impl_code_str += "        *rsp = nullptr;\n";
    m_impl_code_str += "        *rsp_sge_num = 0;\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::LogWarn((char *)\"" + method_name + " return error.\");\n";
    m_impl_code_str += "        return;\n";
    m_impl_code_str += "    }\n\n";
    m_impl_code_str += "    flowbuf_sge_t rsp_sge[URPC_SGE_NUM];\n";
    m_impl_code_str += "    urpc_sgl_t rsp_sgl = {.sge = rsp_sge};\n";
    m_impl_code_str += "    rsp_->serialize((void *)&rsp_sgl);\n";
    m_impl_code_str += "    rsp_sgl.sge[0].addr -= urpc_hdr_size_get(URPC_RSP, 0) +"
        " urpc_ext_hdr_size_get(URPC_RSP, FUNC_DEF_GENERAL, 0);\n";
    m_impl_code_str += "    rsp_sgl.sge[0].length += urpc_hdr_size_get(URPC_RSP, 0) +"
        " urpc_ext_hdr_size_get(URPC_RSP, FUNC_DEF_GENERAL, 0);\n";
    m_impl_code_str += "    ::urpc::internal::CHelper::GetSgesWithSgl(&rsp_sgl, rsp, rsp_sge_num);\n";
    m_impl_code_str += "}\n\n";
}

void CppUrpcEProcessor::generate_method(const shared_ptr<const ServiceDesc> service,
    const shared_ptr<const MethodDesc> method)
{
    std::string service_name = service->get_name();
    std::string req_name = CppCommon::get_service_request_type(method);
    std::string rsp_name = CppCommon::get_service_reply_type(method);

    // Add method stub
    if (method->is_stream(MethodDesc::TYPE_REQUEST) || method->is_stream(MethodDesc::TYPE_REPLY)) {
        generate_stream_stub(service_name, method, req_name, rsp_name);
    } else {
        generate_unary_stub(service_name, method->get_name(), req_name, rsp_name);
        generate_async_unary_stub_tag(service_name, method->get_name(), req_name);
        generate_async_unary_stub_cq(service_name, method->get_name(), req_name, rsp_name, false);
    }

    // Add method service
    if (method->is_async()) {
        generate_async_unary_wrapper(service_name, method->get_name(), req_name, rsp_name);
    } else if (method->is_stream(MethodDesc::TYPE_REQUEST) || method->is_stream(MethodDesc::TYPE_REPLY)) {
        generate_stream_wrapper(service_name, method, req_name, rsp_name);
    } else {
        generate_unary_wrapper(service_name, method->get_name(), req_name, rsp_name);
    }
}

static std::string get_rpc_type(const shared_ptr<MethodDesc> method)
{
    std::string rpc_type;
    if (method->is_stream(MethodDesc::TYPE_REQUEST) && method->is_stream(MethodDesc::TYPE_REPLY)) {
        rpc_type = "::urpc::internal::RpcType::BIDI_STREAMING";
    } else if (method->is_stream(MethodDesc::TYPE_REQUEST)) {
        rpc_type = "::urpc::internal::RpcType::CLIENT_STREAMING";
    } else if (method->is_stream(MethodDesc::TYPE_REPLY)) {
        rpc_type = "::urpc::internal::RpcType::SERVER_STREAMING";
    } else {
        rpc_type = "::urpc::internal::RpcType::NORMAL";
    }
    return rpc_type;
}

void CppUrpcEProcessor::generate_add_method(const shared_ptr<const ServiceDesc> service)
{
    std::string service_name = service->get_name();
    for (uint32_t i = 0; i < service->method_count(); i++) {
        shared_ptr<MethodDesc> method = service->lookup_method(i);
        if (method == nullptr) {
            m_err = true;
            return;
        }

        std::string rpcType = get_rpc_type(method);
        if (method->is_async()) {
            m_impl_code_str += "    AddMethod(new ::urpc::internal::ServiceMethod(\"" +
                m_namespace_full_name + "::" + service_name + "::" + method->get_name() +
                "\", URPC_HANDLER_ASYNC, " + rpcType + ", " +
                m_namespace_type_name + "_" + service_name + "_" + method->get_name() + "Wrapper, (void *)this));\n";
        } else if (method->is_stream(MethodDesc::TYPE_REQUEST) ||
                   method->is_stream(MethodDesc::TYPE_REPLY)) {
            m_impl_code_str += "    AddMethod(new ::urpc::internal::ServiceMethod(\"" +
                m_namespace_full_name + "::" + service_name + "::" + method->get_name() +
                "\", URPC_HANDLER_ASYNC, " + rpcType + ", " +
                m_namespace_type_name + "_" + service_name + "_" + method->get_name() + "Wrapper, (void *)this));\n";
        } else {
            m_impl_code_str += "    AddMethod(new ::urpc::internal::ServiceMethod(\"" +
                m_namespace_full_name + "::" + service_name + "::" + method->get_name() +
                "\", " + rpcType + ", " +
                m_namespace_type_name + "_" + service_name + "_" + method->get_name() + "Wrapper, (void *)this));\n";
        }
    }

    return;
}

void CppUrpcEProcessor::generate_cpp(const shared_ptr<const ServiceDesc> service)
{
    std::string service_name = service->get_name();

    // Service Constructor
    m_impl_code_str += service_name + "::Service::~Service() {}\n\n";

    m_impl_code_str += service_name + "::Service::Service() : ::urpc::Service() {\n";
    generate_add_method(service);
    if (m_err) {
        return;
    }
    m_impl_code_str += "}\n\n";

    m_impl_code_str += service_name + "::Service::Service(::urpc::ServiceOption &option) : "
        "::urpc::Service(option) {\n";
    generate_add_method(service);
    if (m_err) {
        return;
    }
    m_impl_code_str += "}\n\n";

    // add each method
    for (uint32_t i = 0; i < service->method_count(); i++) {
        shared_ptr<MethodDesc> method = service->lookup_method(i);
        if (method == nullptr) {
            m_err = true;
            return;
        }
        generate_method(service, method);
    }

    return;
}

void CppUrpcEProcessor::generate_common_unary_stub(const std::string& service_name, const std::string& method_name,
    const std::string& req_name, const std::string& rsp_name, bool with_option)
{
    std::string option_str = with_option ? ", ::urpc::MessageOption &option" : "";
    m_impl_code_str += "::urpc::Status " + service_name + "::Stub::" + method_name + "(" +
        req_name + " *req, " + rsp_name + " **rsp" + option_str + ")\n";
    m_impl_code_str += "{\n";
    m_impl_code_str += "    int32_t status;\n";
    m_impl_code_str += "    urpc_sgl_t rsp_sgl;\n";
    m_impl_code_str += "    if (rsp == nullptr) {\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::LogWarn((char *)\"Response is nullptr.\");\n";
    m_impl_code_str += "        return ::urpc::Status(-1);\n";
    m_impl_code_str += "    }\n\n";

    option_str = with_option ? ", option" : "";
    m_impl_code_str += "    status = StubMethod(\"" + m_namespace_full_name + "::" + service_name + "::" + method_name +
        "\", req, &rsp_sgl" + option_str + ");\n";
    m_impl_code_str += "    if (status != 0) {\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::LogWarn((char *)\"Error status.\");\n";
    m_impl_code_str += "        return ::urpc::Status(status);\n";
    m_impl_code_str += "    }\n\n";
    m_impl_code_str += "    *rsp = " + rsp_name + "::deserialize((void *)&rsp_sgl);\n";
    m_impl_code_str += "    if (*rsp == nullptr) {\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::FreeSgl(&rsp_sgl);\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to deserialize " + rsp_name;
    m_impl_code_str += " in [" + service_name + "::" + method_name + "].\");\n";
    m_impl_code_str += "        return ::urpc::Status(-1);\n";
    m_impl_code_str += "    }\n";
    m_impl_code_str += "    ::urpc::internal::CHelper::FreeConvertSge(rsp_sgl.sge);\n\n";
    m_impl_code_str += "    return ::urpc::Status::OK;\n";
    m_impl_code_str += "}\n\n";
}
}
}