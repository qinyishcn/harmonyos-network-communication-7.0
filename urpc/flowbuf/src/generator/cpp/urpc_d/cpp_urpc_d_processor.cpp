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
#include "cpp_urpc_d_processor.h"


using namespace std;
namespace flowbuf {
namespace urpc_d {

bool CppUrpcDProcessor::generate_code()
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

void CppUrpcDProcessor::generate_stream_stub(const shared_ptr<MethodDesc> method)
{
    bool client_s = method->is_stream(MethodDesc::TYPE_REQUEST);
    bool server_s = method->is_stream(MethodDesc::TYPE_REPLY);
    string rsp_name = CppCommon::get_service_reply_type(method);
    string method_name = method->get_name();
    string req_name = CppCommon::get_service_request_type(method);
    if (client_s && !server_s) {
        m_head_code_str += "        ::urpc::ClientStreamWriter<" + req_name + ", " + rsp_name + "> *" + method_name +
            "(" + rsp_name + " **rsp);\n";
        m_head_code_str += "        ::urpc::ClientStreamWriter<" + req_name + ", " + rsp_name + "> *" + method_name +
            "(" + rsp_name + " **rsp, ::urpc::MessageOption &option);\n\n";
    } else if (!client_s && server_s) {
        m_head_code_str += "        ::urpc::ClientStreamReader<" +  rsp_name + "> *" + method_name +
            "(" + req_name + " *req);\n";
        m_head_code_str += "        ::urpc::ClientStreamReader<" + rsp_name + "> *" + method_name +
            "(" + req_name + " *req, ::urpc::MessageOption &option);\n";
        m_head_code_str += "        ::urpc::ClientStreamReader<"  + rsp_name + "> *" + method_name +
            "_cq(" + req_name + " *req, ::urpc::CompletionQueue *cq, void *user_ctx, ::urpc::Status *user_status);\n";
        m_head_code_str += "        ::urpc::ClientStreamReader<"  + rsp_name + "> *" + method_name + "_cq(" +
            req_name + " *req, ::urpc::CompletionQueue *cq, void *user_ctx, ::urpc::Status *user_status," +
            " ::urpc::MessageOption &option);\n";
        m_head_code_str += "        ::urpc::ClientStreamReader<"  + rsp_name + "> *" + method_name + "_multicq(" +
            req_name + " *req, ::urpc::MultipleCompletionQueue *cq, void *user_ctx, ::urpc::Status *user_status);\n";
        m_head_code_str += "        ::urpc::ClientStreamReader<"  + rsp_name + "> *" + method_name + "_multicq(" +
            req_name + " *req, ::urpc::MultipleCompletionQueue *cq, void *user_ctx," +
            " ::urpc::Status *user_status, ::urpc::MessageOption &option);\n\n";
    } else if (client_s && server_s) {
        m_head_code_str += "        ::urpc::ClientStreamReaderWriter<" + req_name +
            ", " + rsp_name + "> *" + method_name + "(void);\n";
        m_head_code_str += "        ::urpc::ClientStreamReaderWriter<" + req_name +
            ", " + rsp_name + "> *" + method_name +
            "(::urpc::MessageOption &option);\n\n";
    }
}

void CppUrpcDProcessor::generate_unary_stub(const shared_ptr<const ServiceDesc> service)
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

        m_head_code_str += "        ::urpc::Status Async" + method_name + "(" + request_type + " *req, " + reply_type +
            " **rsp, ::urpc::MultipleCompletionQueue *cq, void *user_ctx, ::urpc::Status *status);\n";

        m_head_code_str += "        ::urpc::Status Async" + method_name + "(" +
            request_type + " *req, " + reply_type + " **rsp, " + "::urpc::MultipleCompletionQueue *cq, " +
            "void *user_ctx, ::urpc::Status *status, ::urpc::MessageOption &option);\n";

        m_head_code_str += "\n";
    }
    m_head_code_str += "    };\n\n";
}

void CppUrpcDProcessor::generate_stream_service(const shared_ptr<MethodDesc> method)
{
    bool client_s = method->is_stream(MethodDesc::TYPE_REQUEST);
    bool server_s = method->is_stream(MethodDesc::TYPE_REPLY);
    if (client_s && !server_s) {
        m_head_code_str += "        virtual ::urpc::Status " + method->get_name() + "(::urpc::ServerStreamReader<"  +
            CppCommon::get_service_request_type(method) + "> *reader, " +
            CppCommon::get_service_reply_type(method) + " **rsp) = 0;\n";
    } else if (!client_s && server_s) {
        m_head_code_str += "        virtual ::urpc::Status " + method->get_name() + "(" +
            CppCommon::get_service_request_type(method) + " *req, ::urpc::ServerStreamWriter<" +
            CppCommon::get_service_reply_type(method) + "> *writer) = 0;\n";
    } else if (client_s && server_s) {
        m_head_code_str += "        virtual ::urpc::Status " + method->get_name() +
            "(::urpc::ServerStreamReaderWriter<" + CppCommon::get_service_request_type(method) + ", " +
            CppCommon::get_service_reply_type(method) + "> *rw) = 0;\n";
    }
}

void CppUrpcDProcessor::generate_unary_service(const shared_ptr<const ServiceDesc> service)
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
                "Wrapper(struct urpc_sgl *req, void *arg, void *ctx);\n";
        } else if (method->is_stream(MethodDesc::TYPE_REQUEST) ||
                   method->is_stream(MethodDesc::TYPE_REPLY)) {
            generate_stream_service(method);
            wrapper += "void " + m_namespace_type_name + "_" + service->get_name() + "_" + method->get_name() +
                "Wrapper(struct urpc_sgl *req, void *arg, void *ctx);\n";
        } else {
            m_head_code_str += "        virtual ::urpc::Status " + method->get_name() + "(" +
                CppCommon::get_service_request_type(method) + " *req, " +
                CppCommon::get_service_reply_type(method) + " **rsp, ::urpc::ServerUnaryCtx *ctx) = 0;\n";
            wrapper += "void " + m_namespace_type_name + "_" + service->get_name() + "_" + method->get_name() +
                "Wrapper(struct urpc_sgl *req, void *arg, struct urpc_sgl *rsp, void *ctx);\n";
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

void CppUrpcDProcessor::generate_h(const shared_ptr<const ServiceDesc> service)
{
    std::string service_name = service->get_name();
    m_head_code_str += "class " + service_name + " final {\n";
    m_head_code_str += "public:\n";
    generate_unary_stub(service);
    generate_unary_service(service);
    m_head_code_str += "\n";
}

void CppUrpcDProcessor::generate_async_unary_stub_tag(const std::string& service_name, const std::string& method_name,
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
    m_impl_code_str += "    int32_t status = tag_->AsyncStubMethod(s_, name.c_str(), req, option, option_);\n";
    m_impl_code_str += async_unary_stub_tag_end;

    m_impl_code_str += "::urpc::Status " + service_name + "::Stub::Async" + method_name + "(" +
        req_name + " *req, ::urpc::AsyncClientUnaryTag *tag, ::urpc::MessageOption &option)\n";
    m_impl_code_str += async_unary_stub_tag_start;
    m_impl_code_str += "    std::string name = \"" + m_namespace_full_name + "::" + service_name + "::" + method_name
        + "\";\n";
    m_impl_code_str += "    int32_t status = tag_->AsyncStubMethod(s_, name.c_str(), req, option, option_);\n";
    m_impl_code_str += async_unary_stub_tag_end;
}

void CppUrpcDProcessor::generate_async_unary_stub_cq(const std::string& service_name, const std::string& method_name,
    const std::string& req_name, const std::string& rsp_name, bool multiple)
{
    std::string cq_str = multiple ? "MultipleCompletionQueue" : "CompletionQueue";
    std::string async_unary_stub_cq_start = "{\n"
    "    std::string name = \"" + m_namespace_full_name + "::" + service_name + "::" + method_name + "\";\n" +
    R"(    if (cq == nullptr) {
        ::urpc::internal::CHelper::LogWarn((char *) "CQ is nullptr.");
        return ::urpc::Status(-EINVAL);
    }
    ::urpc::internal::RequestInfo req_info = {0};
    req_info.deserialize_ptr = new ::urpc::internal::WrapperDeserialize<)" + rsp_name + R"(>();
    req_info.response_ptr = (::urpc::internal::GenericDeserialize **)rsp;
    req_info.status_ptr = user_status;
    req_info.user_ctx = user_ctx;
    req_info.name = name;
    req_info.server_stream = false;
    req_info.interceptor = this->get_interceptor();
)";
    std::string async_unary_stub_cq_end = R"(    return ::urpc::Status(status);
}

)";
    m_impl_code_str += "::urpc::Status " + service_name + "::Stub::Async" + method_name + "(" +
        req_name + " *req, " + rsp_name + " **rsp, " +
        "::urpc::" + cq_str + " *cq, void *user_ctx, ::urpc::Status *user_status)\n";
    m_impl_code_str += async_unary_stub_cq_start;
    m_impl_code_str += "    ::urpc::MessageOption option(option_);\n";
    m_impl_code_str += "    int32_t status = cq->AsyncStubMethod(s_, name.c_str(), req, req_info, option, option_);\n";
    m_impl_code_str += async_unary_stub_cq_end;

    m_impl_code_str += "::urpc::Status " + service_name + "::Stub::Async" + method_name + "(" +
        req_name + " *req, " + rsp_name + " **rsp, " +
        "::urpc::" + cq_str +" *cq, void *user_ctx, ::urpc::Status *user_status, ::urpc::MessageOption &option)\n";
    m_impl_code_str += async_unary_stub_cq_start;
    m_impl_code_str += "    int32_t status = cq->AsyncStubMethod(s_, name.c_str(), req, req_info, option, option_);\n";
    m_impl_code_str += async_unary_stub_cq_end;
}


void CppUrpcDProcessor::generate_unary_stub(const std::string& service_name, const std::string& method_name,
    const std::string& req_name, const std::string& rsp_name)
{
    std::string common_str =
        "    if (status != 0) {\n"
        "        ::urpc::internal::CHelper::LogWarn((char *)\"Error status.\");\n"
        "        return ::urpc::Status(status);\n"
        "    }\n\n"
        "    std::shared_ptr<::urpc::Interceptor> interceptor = get_interceptor();\n"
        "    ::urpc::Metadata md = ::urpc::internal::MetadataHelper::DecodeMetadata(&rsp_sgl);\n"
        "    if (interceptor != nullptr && !interceptor->InterceptPostRecv(name, &rsp_sgl, md).ok()) {\n"
        "        ::urpc::internal::CHelper::FreeSgl(&rsp_sgl);\n"
        "        ::urpc::internal::CHelper::LogWarn((\"Failed to InterceptPostRecv for func_name: \" + name)."
        "c_str());\n"
        "        return ::urpc::Status::INTERCEPT_ERR;\n"
        "    }\n"
        "    ::urpc::internal::MetadataHelper::RemoveMetadata(&rsp_sgl);\n"
        "    *rsp = " + rsp_name + "::deserialize((void *)&rsp_sgl);\n"
        "    if (*rsp == nullptr) {\n"
        "        ::urpc::internal::CHelper::FreeSgl(&rsp_sgl);\n"
        "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to deserialize " + rsp_name +
        " in [" + service_name + "::" + method_name + "].\");\n"
        "        return ::urpc::Status(-1);\n"
        "    }\n\n"
        "    return ::urpc::Status::OK;\n"
        "}\n\n";

    m_impl_code_str += "::urpc::Status " + service_name + "::Stub::" + method_name + "(" +
        req_name + " *req, " + rsp_name + " **rsp)\n";
    m_impl_code_str += "{\n";
    m_impl_code_str += "    int32_t status;\n";
    m_impl_code_str += "    struct urpc_sgl rsp_sgl;\n";
    m_impl_code_str += "    struct urpc_sge rsp_sge[URPC_SGE_NUM] = {0};\n";
    m_impl_code_str += "    rsp_sgl.sge_num = URPC_SGE_NUM;\n";
    m_impl_code_str += "    rsp_sgl.sge = rsp_sge;\n";
    m_impl_code_str += "    if (rsp == nullptr) {\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::LogWarn((char *)\"Response is nullptr.\");\n";
    m_impl_code_str += "        return ::urpc::Status(-1);\n";
    m_impl_code_str += "    }\n\n";
    m_impl_code_str += "    std::string name = \"" + m_namespace_full_name + "::" + service_name + "::" +
        method_name + "\";\n";
    m_impl_code_str += "    status = StubMethod(name.c_str(), req, &rsp_sgl);\n";
    m_impl_code_str += common_str;

    m_impl_code_str += "::urpc::Status " + service_name + "::Stub::" + method_name + "(" +
        req_name + " *req, " + rsp_name + " **rsp, ::urpc::MessageOption &option)\n";
    m_impl_code_str += "{\n";
    m_impl_code_str += "    int32_t status;\n";
    m_impl_code_str += "    struct urpc_sgl rsp_sgl;\n";
    m_impl_code_str += "    struct urpc_sge rsp_sge[URPC_SGE_NUM] = {0};\n";
    m_impl_code_str += "    rsp_sgl.sge_num = URPC_SGE_NUM;\n";
    m_impl_code_str += "    rsp_sgl.sge = rsp_sge;\n";
    m_impl_code_str += "    if (rsp == nullptr) {\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::LogWarn((char *)\"Response is nullptr.\");\n";
    m_impl_code_str += "        return ::urpc::Status(-1);\n";
    m_impl_code_str += "    }\n\n";
    m_impl_code_str += "    std::string name = \"" + m_namespace_full_name + "::" + service_name + "::" +
        method_name + "\";\n";
    m_impl_code_str += "    status = StubMethod(name.c_str(), req, &rsp_sgl, option);\n";
    m_impl_code_str += common_str;
}

void CppUrpcDProcessor::generate_client_streaming_stub(const std::string service_name,
    const std::string method_name, const std::string& req_name, const std::string& rsp_name)
{
    std::string head;
    std::string head_op;
    std::string tail;
    std::string full_name = m_namespace_full_name + "::" + service_name + "::" + method_name;
    head += "::urpc::ClientStreamWriter<" + req_name + ", " + rsp_name + "> *" + service_name + "::Stub::" +
        method_name + "(" + rsp_name + " **rsp)\n";
    head += "{\n";
    head += "    ::urpc::MessageOption option(option_);\n";

    head_op += "::urpc::ClientStreamWriter<" + req_name + ", " + rsp_name + "> *" + service_name + "::Stub::" +
        method_name + "(" + rsp_name + " **rsp, ::urpc::MessageOption &option)\n";
    head_op += "{\n";

    tail += R"(    if (rsp == nullptr) {
        ::urpc::internal::CHelper::LogWarn((char *) "Response is nullptr.");
        return nullptr;
    }
    )";
    tail += "    std::string name = \"" + full_name + "\";\n";
    tail += "    " + req_name + " *req = nullptr;\n\n";

    tail += "    int32_t rsn;\n";

    tail += "    urpc_req_cb_t req_cb = { .wo_ctx = ::urpc::StreamWriterReqCb };\n";
    tail += "    ::urpc::internal::ClientTrigger *tri = ::urpc::internal::ClientTriggerBuilder::Create();\n";
    tail += "    if (tri == nullptr) {\n";
    tail += "        ::urpc::internal::CHelper::LogWarn((char *)\"Trigger is nullptr.\");\n";
    tail += "        return nullptr;\n";
    tail += "    }\n\n";

    tail += "    rsn = ::urpc::StreamStubMethod(s_, name.c_str(), req, req_cb, tri, option, option_);\n";
    tail += "    if (rsn < 0) {\n";
    tail += "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to call StreamStubMethod.\");\n";
    tail += "        ::urpc::internal::ClientTriggerBuilder::Destroy(tri);\n";
    tail += "        return nullptr;\n";
    tail += "    }\n\n";
    tail += "    tri->AddRef();\n";

    tail += "    return ::urpc::internal::ClientStreamWriterBuilder<" + req_name + ", " + rsp_name +
        ">::Create(s_, tri, rsp, rsn, name, option, option_);\n";
    tail += "}\n\n";

    m_impl_code_str += head + tail;
    m_impl_code_str += head_op + tail;
}

void CppUrpcDProcessor::generate_server_streaming_stub(const std::string service_name,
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
        rsp_name + ">::Create(s_, req, name, option_);\n";
    tail += "    urpc_req_cb_t req_cb = { .wo_ctx = ::urpc::StreamReaderReqCb };\n";
    tail += "    reader->GetTrigger()->AddRef();\n";
    tail += "    status = ::urpc::StreamStubMethod(";
    tail += "s_, name.c_str(), req, req_cb, reader->GetTrigger(), option, option_);\n";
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

void CppUrpcDProcessor::generate_server_streaming_cq_stub(const std::string service_name, const std::string method_name,
    const std::string& req_name, const std::string& rsp_name, bool multiple)
{
    std::string head;
    std::string head_op;
    std::string tail;
    std::string cq_str = multiple ? "MultipleCompletionQueue" : "CompletionQueue";
    std::string multi = multiple ? "_multi" : "_";
    std::string full_name = m_namespace_full_name + "::" + service_name + "::" + method_name;
    head += "::urpc::ClientStreamReader<"  + rsp_name + "> *" + service_name + "::Stub::" + method_name + multi +
        "cq(" + req_name + " *req, ::urpc::" + cq_str + " *cq, void *user_ctx, ::urpc::Status *user_status)\n";
    head += "{\n";
    head += "    ::urpc::MessageOption option(option_);\n";

    head_op += "::urpc::ClientStreamReader<"  + rsp_name + "> *" + service_name + "::Stub::" + method_name + multi +
        "cq(" + req_name + " *req, ::urpc::" + cq_str + " *cq, void *user_ctx, ::urpc::Status *user_status," +
        " ::urpc::MessageOption &option)\n";
    head_op += "{\n";

    tail += "    std::string name = \"" + full_name + "\";";
    tail += R"(
    int32_t status;

    if (cq == nullptr) {
        ::urpc::internal::CHelper::LogWarn((char *) "CQ is nullptr.");
        return nullptr;
    }

    if (req == nullptr) {
        ::urpc::internal::CHelper::LogWarn((char *) "Request is nullptr.");
        return nullptr;
    }
    )";

    tail += "::urpc::ClientStreamReader<"  + rsp_name + "> *reader = ::urpc::internal::ClientStreamReaderBuilder<" +
        rsp_name + ">::Create(s_, req, name, option_);\n";

    tail += R"(
    ::urpc::internal::RequestInfo req_info = {0};
    req_info.status_ptr = user_status;
    req_info.user_ctx = user_ctx;
    req_info.name = name;
    req_info.server_stream = true;
    req_info.client_trigger = reader->GetTrigger();
    req_info.interceptor = this->get_interceptor();
    )";

    tail += "reader->GetTrigger()->AddRef();\n";
    tail += "    status = cq->AsyncStubMethod(s_, name.c_str(), req, req_info, option, option_);\n";
    tail += "    if (status < 0) {\n";
    tail += "        reader->GetTrigger()->RemoveRef();\n";
    tail += "        delete reader;\n";
    tail += "        ::urpc::internal::CHelper::LogWarn((char *) \"Error status in AsyncStubMethod.\");\n";
    tail += "        return nullptr;\n";
    tail += "    }\n\n";
    tail += "    return reader;\n";
    tail += "}\n";

    m_impl_code_str += head + tail + "\n";
    m_impl_code_str += head_op + tail + "\n";
}

void CppUrpcDProcessor::generate_bidirectional_streaming_stub(const std::string service_name,
    const std::string method_name, const std::string& req_name, const std::string& rsp_name)
{
    std::string head;
    std::string head_op;
    std::string tail;
    std::string full_name = m_namespace_full_name + "::" + service_name + "::" + method_name;
    head += "::urpc::ClientStreamReaderWriter<" + req_name + ", " + rsp_name + "> *" + service_name + "::Stub::" +
        method_name + "(void)\n";
    head += "{\n";
    head += "    ::urpc::MessageOption option(option_);\n";

    head_op += "::urpc::ClientStreamReaderWriter<" + req_name + ", " + rsp_name + "> *" + service_name + "::Stub::" +
        method_name + "(::urpc::MessageOption &option)\n";
    head_op += "{\n";

    tail += "    std::string name = \"" + full_name + "\";\n";
    tail += "    " + req_name + " *req = nullptr;\n";
    tail += R"(
    int32_t rsn;

    urpc_req_cb_t req_cb = { .wo_ctx = ::urpc::StreamReaderReqCb };
    ::urpc::internal::ClientTrigger *tri = ::urpc::internal::ClientTriggerBuilder::Create();
    if (tri == nullptr) {
        ::urpc::internal::CHelper::LogWarn((char *) "Trigger is nullptr.");
        return nullptr;
    }

    rsn = ::urpc::StreamStubMethod(s_, name.c_str(), req, req_cb, tri, option, option_);
    if (rsn < 0) {
        ::urpc::internal::CHelper::LogWarn((char *) "Failed to call StreamStubMethod.");
        ::urpc::internal::ClientTriggerBuilder::Destroy(tri);
        return nullptr;
    }

    tri->AddRef();
    )";
    tail += "return ::urpc::internal::ClientStreamReaderWriterBuilder<" + req_name + ", " + rsp_name +
        ">::Create(s_, tri, rsn, name, option, option_);\n";
    tail += "}\n\n";

    m_impl_code_str += head + tail;
    m_impl_code_str += head_op + tail;
}

void CppUrpcDProcessor::generate_stream_stub(const std::string& service_name,
    const shared_ptr<const MethodDesc> method, const std::string& req_name, const std::string& rsp_name)
{
    bool client_s = method->is_stream(MethodDesc::TYPE_REQUEST);
    bool server_s = method->is_stream(MethodDesc::TYPE_REPLY);
    if (client_s && !server_s) {
        generate_client_streaming_stub(service_name, method->get_name(), req_name, rsp_name);
    } else if (!client_s && server_s) {
        generate_server_streaming_stub(service_name, method->get_name(), req_name, rsp_name);
        generate_server_streaming_cq_stub(service_name, method->get_name(), req_name, rsp_name, false);
        generate_server_streaming_cq_stub(service_name, method->get_name(), req_name, rsp_name, true);
    } else if (client_s && server_s) {
        generate_bidirectional_streaming_stub(service_name, method->get_name(), req_name, rsp_name);
    }
}

void CppUrpcDProcessor::generate_async_unary_wrapper(const std::string& service_name,
    const std::string& method_name, const std::string& req_name, const std::string& rsp_name)
{
    m_impl_code_str += "extern \"C\" void " + m_namespace_type_name + "_" + service_name + "_" + method_name +
        "Wrapper(struct urpc_sgl *req, void *arg, void *ctx)\n";
    m_impl_code_str += "{\n";
    m_impl_code_str += "    " + service_name + "::Service *service = (" + service_name + "::Service *)arg;\n";
    m_impl_code_str += "\n";
    m_impl_code_str += "    std::string name = \"" + m_namespace_full_name + "::" + service_name + "::" + method_name
        + "\";\n";
    m_impl_code_str += "    std::shared_ptr<::urpc::Interceptor> interceptor = service->get_interceptor();\n";
    m_impl_code_str += "    ::urpc::Metadata md = ::urpc::internal::MetadataHelper::DecodeMetadata(req);\n";
    m_impl_code_str += "    if (interceptor != nullptr && !interceptor->InterceptPostRecv(name, req, md).ok()) {\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::FreeSgl(req);\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::LogWarn((\"Failed to InterceptPostRecv ";
    m_impl_code_str += "for func_name: \" + name).c_str());\n";
    m_impl_code_str += "        return;\n";
    m_impl_code_str += "    }\n";
    m_impl_code_str += "    ::urpc::internal::MetadataHelper::RemoveMetadata(req);\n";
    m_impl_code_str += "    " + req_name + "*r = " + req_name + "::deserialize((void *)req);\n";
    m_impl_code_str += "    if (r == nullptr) {\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::FreeSgl(req);\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to deserialize " + req_name;
    m_impl_code_str += " in [" + service_name + "::" + method_name + "].\");\n";
    m_impl_code_str += "        return;\n";
    m_impl_code_str += "    }\n\n";
    m_impl_code_str += "    ::urpc::ServiceOption option = service->get_option();\n";
    m_impl_code_str += "    ::urpc::AsyncServerUnaryWriter<" + rsp_name +
        "> *writer = ::urpc::internal::AsyncServerUnaryWriterBuilder<" + rsp_name + ">::Create(ctx, name, option);\n";
    m_impl_code_str += "    if (writer == nullptr) {\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::FreeSgl(req);\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to create writer";
    m_impl_code_str += " in [" + service_name + "::" + method_name + "].\");\n";
    m_impl_code_str += "        return;\n";
    m_impl_code_str += "    }\n";
    m_impl_code_str += "    service->" + method_name + "(r, writer);\n";
    m_impl_code_str += "}\n\n";
}

void CppUrpcDProcessor::generate_client_streaming_wrapper(const std::string& service_name,
    const std::string& method_name, const std::string& req_name, const std::string& rsp_name)
{
    m_impl_code_str += "extern \"C\" void " + m_namespace_type_name + "_" + service_name + "_" + method_name +
        "Wrapper(struct urpc_sgl *req, void *arg, void *ctx)\n";
    m_impl_code_str += "{\n";
    m_impl_code_str += "    " + service_name + "::Service *service = (" + service_name + "::Service *)arg;\n";
    m_impl_code_str += "    std::string name = \"" + m_namespace_full_name + "::" + service_name + "::" + method_name
        + "\";\n";
    m_impl_code_str += "    " + rsp_name + " *rsp = nullptr;\n\n";
    m_impl_code_str += "    ::urpc::internal::CHelper::FreeSgl(req);\n";
    m_impl_code_str += "    ::urpc::ServiceOption option = service->get_option();\n";
    m_impl_code_str += "    ::urpc::ServerStreamReader<" + req_name +
        "> *reader = ::urpc::internal::ServerStreamReaderBuilder<" + req_name + ">::Create(ctx, name, option);\n";
    m_impl_code_str += "    if (reader == nullptr) {\n";
    m_impl_code_str += "    ::urpc::internal::CHelper::LogWarn((char *)\"Reader is nullptr.\");\n";
    m_impl_code_str += "        return;\n";
    m_impl_code_str += "    }\n";
    m_impl_code_str += "    service->" + method_name + "(reader, &rsp);\n";
    m_impl_code_str += "    reader->Finish(rsp);\n";
    m_impl_code_str += "    delete reader;\n";
    m_impl_code_str += "}\n\n";
}

void CppUrpcDProcessor::generate_server_streaming_wrapper_callback(const std::string& service_name,
    const std::string& method_name, const std::string& rsp_name)
{
    m_impl_code_str += "extern \"C\" void " + m_namespace_type_name + "_" + service_name + "_" + method_name +
        "Wrapper_callback(void *arg, void *ctx)\n";
    m_impl_code_str += "{\n";
    m_impl_code_str += "    " + service_name + "::Service *service = (" + service_name + "::Service *)arg;\n";
    m_impl_code_str += "    service->" + method_name + "(nullptr, (::urpc::ServerStreamWriter<" + rsp_name +
        "> *)ctx);\n";
    m_impl_code_str += "}\n\n";
}

void CppUrpcDProcessor::generate_server_streaming_wrapper(const std::string& service_name,
    const std::string& method_name, const std::string& req_name, const std::string& rsp_name)
{
    generate_server_streaming_wrapper_callback(service_name, method_name, rsp_name);
    m_impl_code_str += "extern \"C\" void " + m_namespace_type_name + "_" + service_name + "_" + method_name +
        "Wrapper(struct urpc_sgl *req, void *arg, void *ctx)\n";
    m_impl_code_str += "{\n";
    m_impl_code_str += "    " + service_name + "::Service *service = (" + service_name + "::Service *)arg;\n";
    m_impl_code_str += "    ::urpc::internal::UrpcBaseCtx ctx_(ctx);\n";
    m_impl_code_str += "    ::urpc::ServerStreamWriter<" + rsp_name + "> *writer = nullptr;\n";
    m_impl_code_str += "    " + req_name + " *r = nullptr;\n";
    m_impl_code_str += "    if (ctx_.m_stream_psn == 0) {\n";
    m_impl_code_str += "        std::string name = \"" + m_namespace_full_name + "::" + service_name + "::" +
        method_name + "\";\n";
    m_impl_code_str += "        std::shared_ptr<::urpc::Interceptor> interceptor = service->get_interceptor();\n";
    m_impl_code_str += "        ::urpc::Metadata md = ::urpc::internal::MetadataHelper::DecodeMetadata(req);\n";
    m_impl_code_str += "        if (interceptor != nullptr && !interceptor->InterceptPostRecv(name, req, md).ok())";
    m_impl_code_str += " {\n";
    m_impl_code_str += "            ::urpc::internal::CHelper::FreeSgl(req);\n";
    m_impl_code_str += "            ::urpc::internal::CHelper::LogWarn((\"Failed to InterceptPostRecv ";
    m_impl_code_str += "for func_name: \" + name).c_str());\n";
    m_impl_code_str += "            return;\n";
    m_impl_code_str += "        }\n";
    m_impl_code_str += "        ::urpc::internal::MetadataHelper::RemoveMetadata(req);\n";
    m_impl_code_str += "        r = " + req_name + "::deserialize((void *)req);\n";
    m_impl_code_str += "        if (r == nullptr) {\n";
    m_impl_code_str += "            ::urpc::internal::CHelper::FreeSgl(req);\n";
    m_impl_code_str += "            ::urpc::internal::CHelper::LogWarn((char *)\"Failed to deserialize " + req_name;
    m_impl_code_str += " in [" + service_name + "::" + method_name + "].\");\n";
    m_impl_code_str += "            return;\n";
    m_impl_code_str += "        }\n\n";
    m_impl_code_str += "        ::urpc::ServiceOption option = service->get_option();\n";
    m_impl_code_str += "        writer = ::urpc::internal::ServerStreamWriterBuilder<" + rsp_name +
        ">::Create(ctx_, name, option,\n";
    m_impl_code_str += "            arg, " + m_namespace_type_name + "_" + service_name + "_" + method_name +
        "Wrapper_callback);\n";
    m_impl_code_str += "        if (writer == nullptr) {\n";
    m_impl_code_str += "            ::urpc::internal::CHelper::FreeSgl(req);\n";
    m_impl_code_str += "            ::urpc::internal::CHelper::LogWarn((char *)\"Failed to create writer";
    m_impl_code_str += " in [" + service_name + "::" + method_name + "].\");\n";
    m_impl_code_str += "            return;\n";
    m_impl_code_str += "        }\n";
    m_impl_code_str += "        service->" + method_name + "(r, writer);\n";
    m_impl_code_str += "        return;\n";
    m_impl_code_str += "    }\n";
    m_impl_code_str += "    writer = ::urpc::internal::ServerStreamWriterBuilder<" + rsp_name + ">::Update(ctx_);\n";
    m_impl_code_str += "    if (writer != nullptr) {\n";
    m_impl_code_str += "        service->" + method_name + "(r, writer);\n";
    m_impl_code_str += "    }\n";
    m_impl_code_str += "}\n\n";
}

void CppUrpcDProcessor::generate_bidirectional_streaming_wrapper(const std::string& service_name,
    const std::string& method_name, const std::string& req_name, const std::string& rsp_name)
{
    m_impl_code_str += "extern \"C\" void " + m_namespace_type_name + "_" + service_name + "_" + method_name +
        "Wrapper(struct urpc_sgl *req, void *arg, void *ctx)\n";
    m_impl_code_str += "{\n";
    m_impl_code_str += "    " + service_name + "::Service *service = (" + service_name + "::Service *)arg;\n\n";
    m_impl_code_str += "    std::string name = \"" + m_namespace_full_name + "::" + service_name + "::" + method_name
        + "\";\n";
    m_impl_code_str += "    ::urpc::internal::CHelper::FreeSgl(req);\n";
    m_impl_code_str += "    ::urpc::ServiceOption option = service->get_option();\n";
    m_impl_code_str += "    ::urpc::ServerStreamReaderWriter<" + req_name + ", " + rsp_name +
        "> *rw = ::urpc::internal::ServerStreamReaderWriterBuilder<" + req_name + ", " + rsp_name +
        ">::Create(ctx, name, option);\n";
    m_impl_code_str += "    if (rw == nullptr) {\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::LogWarn((char *)\"ReaderWriter is nullptr.\");\n";
    m_impl_code_str += "        return;\n";
    m_impl_code_str += "    }\n";
    m_impl_code_str += "    service->" + method_name + "(rw);\n";
    m_impl_code_str += "    delete rw;\n";
    m_impl_code_str += "}\n\n";
}

void CppUrpcDProcessor::generate_stream_wrapper(const std::string& service_name,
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

void CppUrpcDProcessor::generate_unary_wrapper(const std::string& service_name,
    const std::string& method_name, const std::string& req_name, const std::string& rsp_name)
{
    m_impl_code_str += "extern \"C\" void " + m_namespace_type_name + "_" + service_name + "_" + method_name +
        "Wrapper(struct urpc_sgl *req, void *arg, struct urpc_sgl *rsp, void *ctx)\n{\n";

    m_impl_code_str += "    " + rsp_name + " *rsp_ = nullptr;\n";
    m_impl_code_str += "    " + service_name + "::Service *service = (" + service_name + "::Service *)arg;\n\n";
    m_impl_code_str += "    std::string name = \"" + m_namespace_full_name + "::" + service_name + "::" + method_name
        + "\";\n";
    m_impl_code_str += "    std::shared_ptr<::urpc::Interceptor> interceptor = service->get_interceptor();\n";
    m_impl_code_str += "    ::urpc::Metadata md = ::urpc::internal::MetadataHelper::DecodeMetadata(req);\n";
    m_impl_code_str += "    if (interceptor != nullptr && !interceptor->InterceptPostRecv(name, req, md).ok()) {\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::FreeSgl(req);\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::LogWarn((\"Failed to InterceptPostRecv";
    m_impl_code_str += "for func_name: \" + name).c_str());\n";
    m_impl_code_str += "        return;\n";
    m_impl_code_str += "    }\n";
    m_impl_code_str += "    ::urpc::internal::MetadataHelper::RemoveMetadata(req);\n";
    m_impl_code_str += "    " + req_name + " *r = " + req_name + "::deserialize((void *)req);\n";
    m_impl_code_str += "    if (r == nullptr) {\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::FreeSgl(req);\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to deserialize " + req_name;
    m_impl_code_str += " in [" + service_name + "::" + method_name + "].\");\n";
    m_impl_code_str += "        rsp->sge_num = 0;\n";
    m_impl_code_str += "        return;\n";
    m_impl_code_str += "    }\n\n";
    m_impl_code_str += "    ::urpc::ServerUnaryCtx unary_ctx(ctx);\n";
    m_impl_code_str += "    ::urpc::Status status = service->" + method_name + "(r, &rsp_, &unary_ctx);\n";
    m_impl_code_str += "    if (!status.ok() || rsp_ == nullptr) {\n";
    m_impl_code_str += "        rsp->sge_num = 0;\n";
    m_impl_code_str += "        ::urpc::internal::CHelper::LogWarn((char *)\"" + method_name + " return error.\");\n";
    m_impl_code_str += "        return;\n";
    m_impl_code_str += "    }\n\n";
    m_impl_code_str += "    rsp_->serialize((void *)rsp);\n";
    m_impl_code_str += "    ::urpc::Metadata rsp_md;\n";
    m_impl_code_str += "    int32_t res = ::urpc::internal::MetadataHelper::InterceptPreSend(\n";
    m_impl_code_str += "        rsp, name, rsp_md, interceptor, \"" + m_namespace_type_name + "_" + service_name + "_" +
        method_name + "Wrapper\");\n";
    m_impl_code_str += "    if (res < 0) {\n";
    m_impl_code_str += "        rsp->sge_num = UINT32_MAX;\n";
    m_impl_code_str += "        return;\n";
    m_impl_code_str += "    }\n";
    m_impl_code_str += "    return;\n}\n\n";
}

void CppUrpcDProcessor::generate_method(const shared_ptr<const ServiceDesc> service,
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
        generate_async_unary_stub_cq(service_name, method->get_name(), req_name, rsp_name, true);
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

void CppUrpcDProcessor::generate_add_method(const shared_ptr<const ServiceDesc> service)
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
                "\", URPC_HANDLER_STREAM, " + rpcType + ", " +
                m_namespace_type_name + "_" + service_name + "_" + method->get_name() + "Wrapper, (void *)this));\n";
        } else {
            m_impl_code_str += "    AddMethod(new ::urpc::internal::ServiceMethod(\"" +
                m_namespace_full_name + "::" + service_name + "::" + method->get_name() +
                "\", URPC_HANDLER_RAW, " + rpcType + ", " +
                m_namespace_type_name + "_" + service_name + "_" + method->get_name() + "Wrapper, (void *)this));\n";
        }
    }

    return;
}

void CppUrpcDProcessor::generate_cpp(const shared_ptr<const ServiceDesc> service)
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

}
}