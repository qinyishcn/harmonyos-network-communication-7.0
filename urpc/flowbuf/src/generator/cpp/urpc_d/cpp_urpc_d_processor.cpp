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

bool CppUrpcDProcessor::GenerateCode()
{
    std::string packageName = m_file->get_package();
    m_namespaceTypeName = CppCommon::GetTypename(packageName);
    m_namespaceFullName = CppCommon::GetNamespace(packageName);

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
    bool clientS = method->is_stream(MethodDesc::TYPE_REQUEST);
    bool serverS = method->is_stream(MethodDesc::TYPE_REPLY);
    string rspName = CppCommon::get_service_reply_type(method);
    string methodName = method->get_name();
    string reqName = CppCommon::get_service_request_type(method);
    if (clientS && !serverS) {
        m_headCodeStr += "        ::urpc::ClientStreamWriter<" + reqName + ", " + rspName + "> *" + methodName +
            "(" + rspName + " **rsp);\n";
        m_headCodeStr += "        ::urpc::ClientStreamWriter<" + reqName + ", " + rspName + "> *" + methodName +
            "(" + rspName + " **rsp, ::urpc::MessageOption &option);\n\n";
    } else if (!clientS && serverS) {
        m_headCodeStr += "        ::urpc::ClientStreamReader<" +  rspName + "> *" + methodName +
            "(" + reqName + " *req);\n";
        m_headCodeStr += "        ::urpc::ClientStreamReader<" + rspName + "> *" + methodName +
            "(" + reqName + " *req, ::urpc::MessageOption &option);\n";
        m_headCodeStr += "        ::urpc::ClientStreamReader<"  + rspName + "> *" + methodName +
            "_cq(" + reqName + " *req, ::urpc::CompletionQueue *cq, void *user_ctx, ::urpc::Status *user_status);\n";
        m_headCodeStr += "        ::urpc::ClientStreamReader<"  + rspName + "> *" + methodName + "_cq(" +
            reqName + " *req, ::urpc::CompletionQueue *cq, void *user_ctx, ::urpc::Status *user_status," +
            " ::urpc::MessageOption &option);\n";
        m_headCodeStr += "        ::urpc::ClientStreamReader<"  + rspName + "> *" + methodName + "_multicq(" +
            reqName + " *req, ::urpc::MultipleCompletionQueue *cq, void *user_ctx, ::urpc::Status *user_status);\n";
        m_headCodeStr += "        ::urpc::ClientStreamReader<"  + rspName + "> *" + methodName + "_multicq(" +
            reqName + " *req, ::urpc::MultipleCompletionQueue *cq, void *user_ctx," +
            " ::urpc::Status *user_status, ::urpc::MessageOption &option);\n\n";
    } else if (clientS && serverS) {
        m_headCodeStr += "        ::urpc::ClientStreamReaderWriter<" + reqName +
            ", " + rspName + "> *" + methodName + "(void);\n";
        m_headCodeStr += "        ::urpc::ClientStreamReaderWriter<" + reqName +
            ", " + rspName + "> *" + methodName +
            "(::urpc::MessageOption &option);\n\n";
    }
}

void CppUrpcDProcessor::GenerateUnaryStub(const shared_ptr<const ServiceDesc> service)
{
    m_headCodeStr += "    class Stub final : public ::urpc::internal::StubInterface {\n";
    m_headCodeStr += "    public:\n";
    m_headCodeStr += "        Stub(::urpc::Session *s) : StubInterface(s) {}\n";
    m_headCodeStr += "        Stub(::urpc::Session *s, ::urpc::StubOption &option) : StubInterface(s, option) {}\n\n";

    for (uint32_t i = 0; i < service->method_count(); i++) {
        shared_ptr<MethodDesc> method = service->lookup_method(i);
        if (method->is_stream(MethodDesc::TYPE_REQUEST) || method->is_stream(MethodDesc::TYPE_REPLY)) {
            generate_stream_stub(method);
            continue;
        }
        string request_type = CppCommon::get_service_request_type(method);
        string reply_type =  CppCommon::get_service_reply_type(method);
        string methodName = method->get_name();
        m_headCodeStr += "        ::urpc::Status " + methodName + "(" +
            request_type + " *req, " + reply_type + " **rsp);\n";
        m_headCodeStr += "        ::urpc::Status " + methodName + "(" +
            request_type + " *req, " + reply_type + " **rsp, ::urpc::MessageOption &option);\n";
        m_headCodeStr += "        ::urpc::Status Async" + methodName + "(" +
            request_type + " *req, ::urpc::AsyncClientUnaryTag *tag);\n";
        m_headCodeStr += "        ::urpc::Status Async" + methodName + "(" +
            request_type + " *req, ::urpc::AsyncClientUnaryTag *tag, ::urpc::MessageOption &option);\n";

        m_headCodeStr += "        ::urpc::Status Async" + methodName + "(" +
            request_type + " *req, " + reply_type + " **rsp, " +
            "::urpc::CompletionQueue *cq, void *user_ctx, ::urpc::Status *status);\n";

        m_headCodeStr += "        ::urpc::Status Async" + methodName + "(" +
            request_type + " *req, " + reply_type + " **rsp, " +
            "::urpc::CompletionQueue *cq, void *user_ctx, ::urpc::Status *status, ::urpc::MessageOption &option);\n";

        m_headCodeStr += "        ::urpc::Status Async" + methodName + "(" + request_type + " *req, " + reply_type +
            " **rsp, ::urpc::MultipleCompletionQueue *cq, void *user_ctx, ::urpc::Status *status);\n";

        m_headCodeStr += "        ::urpc::Status Async" + methodName + "(" +
            request_type + " *req, " + reply_type + " **rsp, " + "::urpc::MultipleCompletionQueue *cq, " +
            "void *user_ctx, ::urpc::Status *status, ::urpc::MessageOption &option);\n";

        m_headCodeStr += "\n";
    }
    m_headCodeStr += "    };\n\n";
}

void CppUrpcDProcessor::generate_stream_service(const shared_ptr<MethodDesc> method)
{
    bool clientS = method->is_stream(MethodDesc::TYPE_REQUEST);
    bool serverS = method->is_stream(MethodDesc::TYPE_REPLY);
    if (clientS && !serverS) {
        m_headCodeStr += "        virtual ::urpc::Status " + method->get_name() + "(::urpc::ServerStreamReader<"  +
            CppCommon::get_service_request_type(method) + "> *reader, " +
            CppCommon::get_service_reply_type(method) + " **rsp) = 0;\n";
    } else if (!clientS && serverS) {
        m_headCodeStr += "        virtual ::urpc::Status " + method->get_name() + "(" +
            CppCommon::get_service_request_type(method) + " *req, ::urpc::ServerStreamWriter<" +
            CppCommon::get_service_reply_type(method) + "> *writer) = 0;\n";
    } else if (clientS && serverS) {
        m_headCodeStr += "        virtual ::urpc::Status " + method->get_name() +
            "(::urpc::ServerStreamReaderWriter<" + CppCommon::get_service_request_type(method) + ", " +
            CppCommon::get_service_reply_type(method) + "> *rw) = 0;\n";
    }
}

void CppUrpcDProcessor::generate_unary_service(const shared_ptr<const ServiceDesc> service)
{
    m_headCodeStr += "    class Service : public ::urpc::Service {\n";
    m_headCodeStr += "    public:\n";
    m_headCodeStr += "        virtual ~Service();\n";
    m_headCodeStr += "        Service();\n";
    m_headCodeStr += "        Service(::urpc::ServiceOption &option);\n";
    std::string wrapper = "";

    for (uint32_t i = 0; i < service->method_count(); i++) {
        shared_ptr<MethodDesc> method = service->lookup_method(i);
        if (method->is_async()) {
            m_headCodeStr += "        virtual ::urpc::Status " + method->get_name() + "(" +
                CppCommon::get_service_request_type(method) + " *req, ::urpc::AsyncServerUnaryWriter<" +
                CppCommon::get_service_reply_type(method) + "> *writer) = 0;\n";
            wrapper += "void " + m_namespaceTypeName + "_" + service->get_name() + "_" + method->get_name() +
                "Wrapper(struct urpc_sgl *req, void *arg, void *ctx);\n";
        } else if (method->is_stream(MethodDesc::TYPE_REQUEST) ||
                   method->is_stream(MethodDesc::TYPE_REPLY)) {
            generate_stream_service(method);
            wrapper += "void " + m_namespaceTypeName + "_" + service->get_name() + "_" + method->get_name() +
                "Wrapper(struct urpc_sgl *req, void *arg, void *ctx);\n";
        } else {
            m_headCodeStr += "        virtual ::urpc::Status " + method->get_name() + "(" +
                CppCommon::get_service_request_type(method) + " *req, " +
                CppCommon::get_service_reply_type(method) + " **rsp, ::urpc::ServerUnaryCtx *ctx) = 0;\n";
            wrapper += "void " + m_namespaceTypeName + "_" + service->get_name() + "_" + method->get_name() +
                "Wrapper(struct urpc_sgl *req, void *arg, struct urpc_sgl *rsp, void *ctx);\n";
        }
    }
    m_headCodeStr += "    };\n};\n\n";

    m_headCodeStr += "#ifdef __cplusplus\n"
        "extern \"C\" {\n"
        "#endif\n";
    m_headCodeStr += wrapper;
    m_headCodeStr += "#ifdef __cplusplus\n"
        "}\n"
        "#endif\n";
}

void CppUrpcDProcessor::generate_h(const shared_ptr<const ServiceDesc> service)
{
    std::string serviceName = service->get_name();
    m_headCodeStr += "class " + serviceName + " final {\n";
    m_headCodeStr += "public:\n";
    GenerateUnaryStub(service);
    generate_unary_service(service);
    m_headCodeStr += "\n";
}

void CppUrpcDProcessor::GenerateAsyncUnaryStubTag(const std::string& serviceName, const std::string& methodName,
    const std::string& reqName)
{
    std::string asyncUnaryStubTagStart = R"({
    if (tag == nullptr) {
        ::urpc::internal::CHelper::LogWarn((char *) "Tag is nullptr.");
        return ::urpc::Status(-EINVAL);
    }
    ::urpc::internal::AsyncClientUnaryTagInterface *tag_ = (::urpc::internal::AsyncClientUnaryTagInterface *)tag;
)";
    std::string asyncUnaryStubTagEnd = R"(    return ::urpc::Status(status);
}

)";
    m_implCodeStr += "::urpc::Status " + serviceName + "::Stub::Async" + methodName + "(" +
        reqName + " *req, ::urpc::AsyncClientUnaryTag *tag)\n";
    m_implCodeStr += asyncUnaryStubTagStart;
    m_implCodeStr += "    ::urpc::MessageOption option(option_);\n";
    m_implCodeStr += "    std::string name = \"" + m_namespaceFullName + "::" + serviceName + "::" + methodName
        + "\";\n";
    m_implCodeStr += "    int32_t status = tag_->AsyncStubMethod(s_, name.c_str(), req, option, option_);\n";
    m_implCodeStr += asyncUnaryStubTagEnd;

    m_implCodeStr += "::urpc::Status " + serviceName + "::Stub::Async" + methodName + "(" +
        reqName + " *req, ::urpc::AsyncClientUnaryTag *tag, ::urpc::MessageOption &option)\n";
    m_implCodeStr += asyncUnaryStubTagStart;
    m_implCodeStr += "    std::string name = \"" + m_namespaceFullName + "::" + serviceName + "::" + methodName
        + "\";\n";
    m_implCodeStr += "    int32_t status = tag_->AsyncStubMethod(s_, name.c_str(), req, option, option_);\n";
    m_implCodeStr += asyncUnaryStubTagEnd;
}

void CppUrpcDProcessor::GenerateAsyncUnaryStubCq(const std::string& serviceName, const std::string& methodName,
    const std::string& reqName, const std::string& rspName, bool multiple)
{
    std::string cqStr = multiple ? "MultipleCompletionQueue" : "CompletionQueue";
    std::string asyncUnaryStubCqStart = "{\n"
    "    std::string name = \"" + m_namespaceFullName + "::" + serviceName + "::" + methodName + "\";\n" +
    R"(    if (cq == nullptr) {
        ::urpc::internal::CHelper::LogWarn((char *) "CQ is nullptr.");
        return ::urpc::Status(-EINVAL);
    }
    ::urpc::internal::RequestInfo req_info = {0};
    req_info.deserialize_ptr = new ::urpc::internal::WrapperDeserialize<)" + rspName + R"(>();
    req_info.response_ptr = (::urpc::internal::GenericDeserialize **)rsp;
    req_info.status_ptr = user_status;
    req_info.user_ctx = user_ctx;
    req_info.name = name;
    req_info.server_stream = false;
    req_info.interceptor = this->get_interceptor();
)";
    std::string asyncUnaryStubCqEnd = R"(    return ::urpc::Status(status);
}

)";
    m_implCodeStr += "::urpc::Status " + serviceName + "::Stub::Async" + methodName + "(" +
        reqName + " *req, " + rspName + " **rsp, " +
        "::urpc::" + cqStr + " *cq, void *user_ctx, ::urpc::Status *user_status)\n";
    m_implCodeStr += asyncUnaryStubCqStart;
    m_implCodeStr += "    ::urpc::MessageOption option(option_);\n";
    m_implCodeStr += "    int32_t status = cq->AsyncStubMethod(s_, name.c_str(), req, req_info, option, option_);\n";
    m_implCodeStr += asyncUnaryStubCqEnd;

    m_implCodeStr += "::urpc::Status " + serviceName + "::Stub::Async" + methodName + "(" +
        reqName + " *req, " + rspName + " **rsp, " +
        "::urpc::" + cqStr +" *cq, void *user_ctx, ::urpc::Status *user_status, ::urpc::MessageOption &option)\n";
    m_implCodeStr += asyncUnaryStubCqStart;
    m_implCodeStr += "    int32_t status = cq->AsyncStubMethod(s_, name.c_str(), req, req_info, option, option_);\n";
    m_implCodeStr += asyncUnaryStubCqEnd;
}


void CppUrpcDProcessor::GenerateUnaryStub(const std::string& serviceName, const std::string& methodName,
    const std::string& reqName, const std::string& rspName)
{
    std::string commonStr =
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
        "    *rsp = " + rspName + "::deserialize((void *)&rsp_sgl);\n"
        "    if (*rsp == nullptr) {\n"
        "        ::urpc::internal::CHelper::FreeSgl(&rsp_sgl);\n"
        "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to deserialize " + rspName +
        " in [" + serviceName + "::" + methodName + "].\");\n"
        "        return ::urpc::Status(-1);\n"
        "    }\n\n"
        "    return ::urpc::Status::OK;\n"
        "}\n\n";

    m_implCodeStr += "::urpc::Status " + serviceName + "::Stub::" + methodName + "(" +
        reqName + " *req, " + rspName + " **rsp)\n";
    m_implCodeStr += "{\n";
    m_implCodeStr += "    int32_t status;\n";
    m_implCodeStr += "    struct urpc_sgl rsp_sgl;\n";
    m_implCodeStr += "    struct urpc_sge rsp_sge[URPC_SGE_NUM] = {0};\n";
    m_implCodeStr += "    rsp_sgl.sge_num = URPC_SGE_NUM;\n";
    m_implCodeStr += "    rsp_sgl.sge = rsp_sge;\n";
    m_implCodeStr += "    if (rsp == nullptr) {\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::LogWarn((char *)\"Response is nullptr.\");\n";
    m_implCodeStr += "        return ::urpc::Status(-1);\n";
    m_implCodeStr += "    }\n\n";
    m_implCodeStr += "    std::string name = \"" + m_namespaceFullName + "::" + serviceName + "::" +
        methodName + "\";\n";
    m_implCodeStr += "    status = StubMethod(name.c_str(), req, &rsp_sgl);\n";
    m_implCodeStr += commonStr;

    m_implCodeStr += "::urpc::Status " + serviceName + "::Stub::" + methodName + "(" +
        reqName + " *req, " + rspName + " **rsp, ::urpc::MessageOption &option)\n";
    m_implCodeStr += "{\n";
    m_implCodeStr += "    int32_t status;\n";
    m_implCodeStr += "    struct urpc_sgl rsp_sgl;\n";
    m_implCodeStr += "    struct urpc_sge rsp_sge[URPC_SGE_NUM] = {0};\n";
    m_implCodeStr += "    rsp_sgl.sge_num = URPC_SGE_NUM;\n";
    m_implCodeStr += "    rsp_sgl.sge = rsp_sge;\n";
    m_implCodeStr += "    if (rsp == nullptr) {\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::LogWarn((char *)\"Response is nullptr.\");\n";
    m_implCodeStr += "        return ::urpc::Status(-1);\n";
    m_implCodeStr += "    }\n\n";
    m_implCodeStr += "    std::string name = \"" + m_namespaceFullName + "::" + serviceName + "::" +
        methodName + "\";\n";
    m_implCodeStr += "    status = StubMethod(name.c_str(), req, &rsp_sgl, option);\n";
    m_implCodeStr += commonStr;
}

void CppUrpcDProcessor::GenerateClientStreamingStub(const std::string serviceName,
    const std::string methodName, const std::string& reqName, const std::string& rspName)
{
    std::string head;
    std::string headOp;
    std::string tail;
    std::string fullName = m_namespaceFullName + "::" + serviceName + "::" + methodName;
    head += "::urpc::ClientStreamWriter<" + reqName + ", " + rspName + "> *" + serviceName + "::Stub::" +
        methodName + "(" + rspName + " **rsp)\n";
    head += "{\n";
    head += "    ::urpc::MessageOption option(option_);\n";

    headOp += "::urpc::ClientStreamWriter<" + reqName + ", " + rspName + "> *" + serviceName + "::Stub::" +
        methodName + "(" + rspName + " **rsp, ::urpc::MessageOption &option)\n";
    headOp += "{\n";

    tail += R"(    if (rsp == nullptr) {
        ::urpc::internal::CHelper::LogWarn((char *) "Response is nullptr.");
        return nullptr;
    }
    )";
    tail += "    std::string name = \"" + fullName + "\";\n";
    tail += "    " + reqName + " *req = nullptr;\n\n";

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

    tail += "    return ::urpc::internal::ClientStreamWriterBuilder<" + reqName + ", " + rspName +
        ">::Create(s_, tri, rsp, rsn, name, option, option_);\n";
    tail += "}\n\n";

    m_implCodeStr += head + tail;
    m_implCodeStr += headOp + tail;
}

void CppUrpcDProcessor::GenerateServerStreamingStub(const std::string serviceName,
    const std::string methodName, const std::string& reqName, const std::string& rspName)
{
    std::string head;
    std::string headOp;
    std::string tail;
    std::string fullName = m_namespaceFullName + "::" + serviceName + "::" + methodName;
    head += "::urpc::ClientStreamReader<"  + rspName + "> *" + serviceName + "::Stub::" + methodName + "(" +
        reqName + " *req)\n";
    head += "{\n";
    head += "    ::urpc::MessageOption option(option_);\n";

    headOp += "::urpc::ClientStreamReader<"  + rspName + "> *" + serviceName + "::Stub::" + methodName + "("
        + reqName + " *req, ::urpc::MessageOption &option)\n";
    headOp += "{\n";

    tail += "    std::string name = \"" + fullName + "\";";
    tail += R"(
    int32_t status;

    if (req == nullptr) {
        ::urpc::internal::CHelper::LogWarn((char *) "Request is nullptr.");
        return nullptr;
    }
    )";

    tail += "::urpc::ClientStreamReader<"  + rspName + "> *reader = ::urpc::internal::ClientStreamReaderBuilder<" +
        rspName + ">::Create(s_, req, name, option_);\n";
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

    m_implCodeStr += head + tail + "\n";
    m_implCodeStr += headOp + tail + "\n";
}

void CppUrpcDProcessor::GenerateServerStreamingCqStub(const std::string serviceName, const std::string methodName,
    const std::string& reqName, const std::string& rspName, bool multiple)
{
    std::string head;
    std::string headOp;
    std::string tail;
    std::string cqStr = multiple ? "MultipleCompletionQueue" : "CompletionQueue";
    std::string multi = multiple ? "_multi" : "_";
    std::string fullName = m_namespaceFullName + "::" + serviceName + "::" + methodName;
    head += "::urpc::ClientStreamReader<"  + rspName + "> *" + serviceName + "::Stub::" + methodName + multi +
        "cq(" + reqName + " *req, ::urpc::" + cqStr + " *cq, void *user_ctx, ::urpc::Status *user_status)\n";
    head += "{\n";
    head += "    ::urpc::MessageOption option(option_);\n";

    headOp += "::urpc::ClientStreamReader<"  + rspName + "> *" + serviceName + "::Stub::" + methodName + multi +
        "cq(" + reqName + " *req, ::urpc::" + cqStr + " *cq, void *user_ctx, ::urpc::Status *user_status," +
        " ::urpc::MessageOption &option)\n";
    headOp += "{\n";

    tail += "    std::string name = \"" + fullName + "\";";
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

    tail += "::urpc::ClientStreamReader<"  + rspName + "> *reader = ::urpc::internal::ClientStreamReaderBuilder<" +
        rspName + ">::Create(s_, req, name, option_);\n";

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

    m_implCodeStr += head + tail + "\n";
    m_implCodeStr += headOp + tail + "\n";
}

void CppUrpcDProcessor::GenerateBidirectionalStreamingStub(const std::string serviceName,
    const std::string methodName, const std::string& reqName, const std::string& rspName)
{
    std::string head;
    std::string headOp;
    std::string tail;
    std::string fullName = m_namespaceFullName + "::" + serviceName + "::" + methodName;
    head += "::urpc::ClientStreamReaderWriter<" + reqName + ", " + rspName + "> *" + serviceName + "::Stub::" +
        methodName + "(void)\n";
    head += "{\n";
    head += "    ::urpc::MessageOption option(option_);\n";

    headOp += "::urpc::ClientStreamReaderWriter<" + reqName + ", " + rspName + "> *" + serviceName + "::Stub::" +
        methodName + "(::urpc::MessageOption &option)\n";
    headOp += "{\n";

    tail += "    std::string name = \"" + fullName + "\";\n";
    tail += "    " + reqName + " *req = nullptr;\n";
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
    tail += "return ::urpc::internal::ClientStreamReaderWriterBuilder<" + reqName + ", " + rspName +
        ">::Create(s_, tri, rsn, name, option, option_);\n";
    tail += "}\n\n";

    m_implCodeStr += head + tail;
    m_implCodeStr += headOp + tail;
}

void CppUrpcDProcessor::generate_stream_stub(const std::string& serviceName,
    const shared_ptr<const MethodDesc> method, const std::string& reqName, const std::string& rspName)
{
    bool clientS = method->is_stream(MethodDesc::TYPE_REQUEST);
    bool serverS = method->is_stream(MethodDesc::TYPE_REPLY);
    if (clientS && !serverS) {
        GenerateClientStreamingStub(serviceName, method->get_name(), reqName, rspName);
    } else if (!clientS && serverS) {
        GenerateServerStreamingStub(serviceName, method->get_name(), reqName, rspName);
        GenerateServerStreamingCqStub(serviceName, method->get_name(), reqName, rspName, false);
        GenerateServerStreamingCqStub(serviceName, method->get_name(), reqName, rspName, true);
    } else if (clientS && serverS) {
        GenerateBidirectionalStreamingStub(serviceName, method->get_name(), reqName, rspName);
    }
}

void CppUrpcDProcessor::GenerateAsyncUnaryWrapper(const std::string& serviceName,
    const std::string& methodName, const std::string& reqName, const std::string& rspName)
{
    m_implCodeStr += "extern \"C\" void " + m_namespaceTypeName + "_" + serviceName + "_" + methodName +
        "Wrapper(struct urpc_sgl *req, void *arg, void *ctx)\n";
    m_implCodeStr += "{\n";
    m_implCodeStr += "    " + serviceName + "::Service *service = (" + serviceName + "::Service *)arg;\n";
    m_implCodeStr += "\n";
    m_implCodeStr += "    std::string name = \"" + m_namespaceFullName + "::" + serviceName + "::" + methodName
        + "\";\n";
    m_implCodeStr += "    std::shared_ptr<::urpc::Interceptor> interceptor = service->get_interceptor();\n";
    m_implCodeStr += "    ::urpc::Metadata md = ::urpc::internal::MetadataHelper::DecodeMetadata(req);\n";
    m_implCodeStr += "    if (interceptor != nullptr && !interceptor->InterceptPostRecv(name, req, md).ok()) {\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::FreeSgl(req);\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::LogWarn((\"Failed to InterceptPostRecv ";
    m_implCodeStr += "for func_name: \" + name).c_str());\n";
    m_implCodeStr += "        return;\n";
    m_implCodeStr += "    }\n";
    m_implCodeStr += "    ::urpc::internal::MetadataHelper::RemoveMetadata(req);\n";
    m_implCodeStr += "    " + reqName + "*r = " + reqName + "::deserialize((void *)req);\n";
    m_implCodeStr += "    if (r == nullptr) {\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::FreeSgl(req);\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to deserialize " + reqName;
    m_implCodeStr += " in [" + serviceName + "::" + methodName + "].\");\n";
    m_implCodeStr += "        return;\n";
    m_implCodeStr += "    }\n\n";
    m_implCodeStr += "    ::urpc::ServiceOption option = service->get_option();\n";
    m_implCodeStr += "    ::urpc::AsyncServerUnaryWriter<" + rspName +
        "> *writer = ::urpc::internal::AsyncServerUnaryWriterBuilder<" + rspName + ">::Create(ctx, name, option);\n";
    m_implCodeStr += "    if (writer == nullptr) {\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::FreeSgl(req);\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to create writer";
    m_implCodeStr += " in [" + serviceName + "::" + methodName + "].\");\n";
    m_implCodeStr += "        return;\n";
    m_implCodeStr += "    }\n";
    m_implCodeStr += "    service->" + methodName + "(r, writer);\n";
    m_implCodeStr += "}\n\n";
}

void CppUrpcDProcessor::GenerateClientStreamingWrapper(const std::string& serviceName,
    const std::string& methodName, const std::string& reqName, const std::string& rspName)
{
    m_implCodeStr += "extern \"C\" void " + m_namespaceTypeName + "_" + serviceName + "_" + methodName +
        "Wrapper(struct urpc_sgl *req, void *arg, void *ctx)\n";
    m_implCodeStr += "{\n";
    m_implCodeStr += "    " + serviceName + "::Service *service = (" + serviceName + "::Service *)arg;\n";
    m_implCodeStr += "    std::string name = \"" + m_namespaceFullName + "::" + serviceName + "::" + methodName
        + "\";\n";
    m_implCodeStr += "    " + rspName + " *rsp = nullptr;\n\n";
    m_implCodeStr += "    ::urpc::internal::CHelper::FreeSgl(req);\n";
    m_implCodeStr += "    ::urpc::ServiceOption option = service->get_option();\n";
    m_implCodeStr += "    ::urpc::ServerStreamReader<" + reqName +
        "> *reader = ::urpc::internal::ServerStreamReaderBuilder<" + reqName + ">::Create(ctx, name, option);\n";
    m_implCodeStr += "    if (reader == nullptr) {\n";
    m_implCodeStr += "    ::urpc::internal::CHelper::LogWarn((char *)\"Reader is nullptr.\");\n";
    m_implCodeStr += "        return;\n";
    m_implCodeStr += "    }\n";
    m_implCodeStr += "    service->" + methodName + "(reader, &rsp);\n";
    m_implCodeStr += "    reader->Finish(rsp);\n";
    m_implCodeStr += "    delete reader;\n";
    m_implCodeStr += "}\n\n";
}

void CppUrpcDProcessor::GenerateServerStreamingWrapperCallback(const std::string& serviceName,
    const std::string& methodName, const std::string& rspName)
{
    m_implCodeStr += "extern \"C\" void " + m_namespaceTypeName + "_" + serviceName + "_" + methodName +
        "Wrapper_callback(void *arg, void *ctx)\n";
    m_implCodeStr += "{\n";
    m_implCodeStr += "    " + serviceName + "::Service *service = (" + serviceName + "::Service *)arg;\n";
    m_implCodeStr += "    service->" + methodName + "(nullptr, (::urpc::ServerStreamWriter<" + rspName +
        "> *)ctx);\n";
    m_implCodeStr += "}\n\n";
}

void CppUrpcDProcessor::GenerateServerStreamingWrapper(const std::string& serviceName,
    const std::string& methodName, const std::string& reqName, const std::string& rspName)
{
    GenerateServerStreamingWrapperCallback(serviceName, methodName, rspName);
    m_implCodeStr += "extern \"C\" void " + m_namespaceTypeName + "_" + serviceName + "_" + methodName +
        "Wrapper(struct urpc_sgl *req, void *arg, void *ctx)\n";
    m_implCodeStr += "{\n";
    m_implCodeStr += "    " + serviceName + "::Service *service = (" + serviceName + "::Service *)arg;\n";
    m_implCodeStr += "    ::urpc::internal::UrpcBaseCtx ctx_(ctx);\n";
    m_implCodeStr += "    ::urpc::ServerStreamWriter<" + rspName + "> *writer = nullptr;\n";
    m_implCodeStr += "    " + reqName + " *r = nullptr;\n";
    m_implCodeStr += "    if (ctx_.m_stream_psn == 0) {\n";
    m_implCodeStr += "        std::string name = \"" + m_namespaceFullName + "::" + serviceName + "::" +
        methodName + "\";\n";
    m_implCodeStr += "        std::shared_ptr<::urpc::Interceptor> interceptor = service->get_interceptor();\n";
    m_implCodeStr += "        ::urpc::Metadata md = ::urpc::internal::MetadataHelper::DecodeMetadata(req);\n";
    m_implCodeStr += "        if (interceptor != nullptr && !interceptor->InterceptPostRecv(name, req, md).ok())";
    m_implCodeStr += " {\n";
    m_implCodeStr += "            ::urpc::internal::CHelper::FreeSgl(req);\n";
    m_implCodeStr += "            ::urpc::internal::CHelper::LogWarn((\"Failed to InterceptPostRecv ";
    m_implCodeStr += "for func_name: \" + name).c_str());\n";
    m_implCodeStr += "            return;\n";
    m_implCodeStr += "        }\n";
    m_implCodeStr += "        ::urpc::internal::MetadataHelper::RemoveMetadata(req);\n";
    m_implCodeStr += "        r = " + reqName + "::deserialize((void *)req);\n";
    m_implCodeStr += "        if (r == nullptr) {\n";
    m_implCodeStr += "            ::urpc::internal::CHelper::FreeSgl(req);\n";
    m_implCodeStr += "            ::urpc::internal::CHelper::LogWarn((char *)\"Failed to deserialize " + reqName;
    m_implCodeStr += " in [" + serviceName + "::" + methodName + "].\");\n";
    m_implCodeStr += "            return;\n";
    m_implCodeStr += "        }\n\n";
    m_implCodeStr += "        ::urpc::ServiceOption option = service->get_option();\n";
    m_implCodeStr += "        writer = ::urpc::internal::ServerStreamWriterBuilder<" + rspName +
        ">::Create(ctx_, name, option,\n";
    m_implCodeStr += "            arg, " + m_namespaceTypeName + "_" + serviceName + "_" + methodName +
        "Wrapper_callback);\n";
    m_implCodeStr += "        if (writer == nullptr) {\n";
    m_implCodeStr += "            ::urpc::internal::CHelper::FreeSgl(req);\n";
    m_implCodeStr += "            ::urpc::internal::CHelper::LogWarn((char *)\"Failed to create writer";
    m_implCodeStr += " in [" + serviceName + "::" + methodName + "].\");\n";
    m_implCodeStr += "            return;\n";
    m_implCodeStr += "        }\n";
    m_implCodeStr += "        service->" + methodName + "(r, writer);\n";
    m_implCodeStr += "        return;\n";
    m_implCodeStr += "    }\n";
    m_implCodeStr += "    writer = ::urpc::internal::ServerStreamWriterBuilder<" + rspName + ">::Update(ctx_);\n";
    m_implCodeStr += "    if (writer != nullptr) {\n";
    m_implCodeStr += "        service->" + methodName + "(r, writer);\n";
    m_implCodeStr += "    }\n";
    m_implCodeStr += "}\n\n";
}

void CppUrpcDProcessor::GenerateBidirectionalStreamingWrapper(const std::string& serviceName,
    const std::string& methodName, const std::string& reqName, const std::string& rspName)
{
    m_implCodeStr += "extern \"C\" void " + m_namespaceTypeName + "_" + serviceName + "_" + methodName +
        "Wrapper(struct urpc_sgl *req, void *arg, void *ctx)\n";
    m_implCodeStr += "{\n";
    m_implCodeStr += "    " + serviceName + "::Service *service = (" + serviceName + "::Service *)arg;\n\n";
    m_implCodeStr += "    std::string name = \"" + m_namespaceFullName + "::" + serviceName + "::" + methodName
        + "\";\n";
    m_implCodeStr += "    ::urpc::internal::CHelper::FreeSgl(req);\n";
    m_implCodeStr += "    ::urpc::ServiceOption option = service->get_option();\n";
    m_implCodeStr += "    ::urpc::ServerStreamReaderWriter<" + reqName + ", " + rspName +
        "> *rw = ::urpc::internal::ServerStreamReaderWriterBuilder<" + reqName + ", " + rspName +
        ">::Create(ctx, name, option);\n";
    m_implCodeStr += "    if (rw == nullptr) {\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::LogWarn((char *)\"ReaderWriter is nullptr.\");\n";
    m_implCodeStr += "        return;\n";
    m_implCodeStr += "    }\n";
    m_implCodeStr += "    service->" + methodName + "(rw);\n";
    m_implCodeStr += "    delete rw;\n";
    m_implCodeStr += "}\n\n";
}

void CppUrpcDProcessor::generate_stream_wrapper(const std::string& serviceName,
    const shared_ptr<const MethodDesc> method, const std::string& reqName, const std::string& rspName)
{
    bool clientS = method->is_stream(MethodDesc::TYPE_REQUEST);
    bool serverS = method->is_stream(MethodDesc::TYPE_REPLY);
    if (clientS && !serverS) {
        GenerateClientStreamingWrapper(serviceName, method->get_name(), reqName, rspName);
    } else if (!clientS && serverS) {
        GenerateServerStreamingWrapper(serviceName, method->get_name(), reqName, rspName);
    } else if (clientS && serverS) {
        GenerateBidirectionalStreamingWrapper(serviceName, method->get_name(), reqName, rspName);
    }
}

void CppUrpcDProcessor::GenerateUnaryWrapper(const std::string& serviceName,
    const std::string& methodName, const std::string& reqName, const std::string& rspName)
{
    m_implCodeStr += "extern \"C\" void " + m_namespaceTypeName + "_" + serviceName + "_" + methodName +
        "Wrapper(struct urpc_sgl *req, void *arg, struct urpc_sgl *rsp, void *ctx)\n{\n";

    m_implCodeStr += "    " + rspName + " *rsp_ = nullptr;\n";
    m_implCodeStr += "    " + serviceName + "::Service *service = (" + serviceName + "::Service *)arg;\n\n";
    m_implCodeStr += "    std::string name = \"" + m_namespaceFullName + "::" + serviceName + "::" + methodName
        + "\";\n";
    m_implCodeStr += "    std::shared_ptr<::urpc::Interceptor> interceptor = service->get_interceptor();\n";
    m_implCodeStr += "    ::urpc::Metadata md = ::urpc::internal::MetadataHelper::DecodeMetadata(req);\n";
    m_implCodeStr += "    if (interceptor != nullptr && !interceptor->InterceptPostRecv(name, req, md).ok()) {\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::FreeSgl(req);\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::LogWarn((\"Failed to InterceptPostRecv";
    m_implCodeStr += "for func_name: \" + name).c_str());\n";
    m_implCodeStr += "        return;\n";
    m_implCodeStr += "    }\n";
    m_implCodeStr += "    ::urpc::internal::MetadataHelper::RemoveMetadata(req);\n";
    m_implCodeStr += "    " + reqName + " *r = " + reqName + "::deserialize((void *)req);\n";
    m_implCodeStr += "    if (r == nullptr) {\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::FreeSgl(req);\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to deserialize " + reqName;
    m_implCodeStr += " in [" + serviceName + "::" + methodName + "].\");\n";
    m_implCodeStr += "        rsp->sge_num = 0;\n";
    m_implCodeStr += "        return;\n";
    m_implCodeStr += "    }\n\n";
    m_implCodeStr += "    ::urpc::ServerUnaryCtx unary_ctx(ctx);\n";
    m_implCodeStr += "    ::urpc::Status status = service->" + methodName + "(r, &rsp_, &unary_ctx);\n";
    m_implCodeStr += "    if (!status.ok() || rsp_ == nullptr) {\n";
    m_implCodeStr += "        rsp->sge_num = 0;\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::LogWarn((char *)\"" + methodName + " return error.\");\n";
    m_implCodeStr += "        return;\n";
    m_implCodeStr += "    }\n\n";
    m_implCodeStr += "    rsp_->serialize((void *)rsp);\n";
    m_implCodeStr += "    ::urpc::Metadata rsp_md;\n";
    m_implCodeStr += "    int32_t res = ::urpc::internal::MetadataHelper::InterceptPreSend(\n";
    m_implCodeStr += "        rsp, name, rsp_md, interceptor, \"" + m_namespaceTypeName + "_" + serviceName + "_" +
        methodName + "Wrapper\");\n";
    m_implCodeStr += "    if (res < 0) {\n";
    m_implCodeStr += "        rsp->sge_num = UINT32_MAX;\n";
    m_implCodeStr += "        return;\n";
    m_implCodeStr += "    }\n";
    m_implCodeStr += "    return;\n}\n\n";
}

void CppUrpcDProcessor::generate_method(const shared_ptr<const ServiceDesc> service,
    const shared_ptr<const MethodDesc> method)
{
    std::string serviceName = service->get_name();
    std::string reqName = CppCommon::get_service_request_type(method);
    std::string rspName = CppCommon::get_service_reply_type(method);

    // Add method stub
    if (method->is_stream(MethodDesc::TYPE_REQUEST) || method->is_stream(MethodDesc::TYPE_REPLY)) {
        generate_stream_stub(serviceName, method, reqName, rspName);
    } else {
        GenerateUnaryStub(serviceName, method->get_name(), reqName, rspName);
        GenerateAsyncUnaryStubTag(serviceName, method->get_name(), reqName);
        GenerateAsyncUnaryStubCq(serviceName, method->get_name(), reqName, rspName, false);
        GenerateAsyncUnaryStubCq(serviceName, method->get_name(), reqName, rspName, true);
    }

    // Add method service
    if (method->is_async()) {
        GenerateAsyncUnaryWrapper(serviceName, method->get_name(), reqName, rspName);
    } else if (method->is_stream(MethodDesc::TYPE_REQUEST) || method->is_stream(MethodDesc::TYPE_REPLY)) {
        generate_stream_wrapper(serviceName, method, reqName, rspName);
    } else {
        GenerateUnaryWrapper(serviceName, method->get_name(), reqName, rspName);
    }
}

static std::string get_rpc_type(const shared_ptr<MethodDesc> method)
{
    std::string rpcType;
    if (method->is_stream(MethodDesc::TYPE_REQUEST) && method->is_stream(MethodDesc::TYPE_REPLY)) {
        rpcType = "::urpc::internal::RpcType::BIDI_STREAMING";
    } else if (method->is_stream(MethodDesc::TYPE_REQUEST)) {
        rpcType = "::urpc::internal::RpcType::CLIENT_STREAMING";
    } else if (method->is_stream(MethodDesc::TYPE_REPLY)) {
        rpcType = "::urpc::internal::RpcType::SERVER_STREAMING";
    } else {
        rpcType = "::urpc::internal::RpcType::NORMAL";
    }
    return rpcType;
}

void CppUrpcDProcessor::generate_add_method(const shared_ptr<const ServiceDesc> service)
{
    std::string serviceName = service->get_name();
    for (uint32_t i = 0; i < service->method_count(); i++) {
        shared_ptr<MethodDesc> method = service->lookup_method(i);
        if (method == nullptr) {
            m_err = true;
            return;
        }

        std::string rpcType = get_rpc_type(method);
        if (method->is_async()) {
            m_implCodeStr += "    AddMethod(new ::urpc::internal::ServiceMethod(\"" +
                m_namespaceFullName + "::" + serviceName + "::" + method->get_name() +
                "\", URPC_HANDLER_ASYNC, " + rpcType + ", " +
                m_namespaceTypeName + "_" + serviceName + "_" + method->get_name() + "Wrapper, (void *)this));\n";
        } else if (method->is_stream(MethodDesc::TYPE_REQUEST) ||
                   method->is_stream(MethodDesc::TYPE_REPLY)) {
            m_implCodeStr += "    AddMethod(new ::urpc::internal::ServiceMethod(\"" +
                m_namespaceFullName + "::" + serviceName + "::" + method->get_name() +
                "\", URPC_HANDLER_STREAM, " + rpcType + ", " +
                m_namespaceTypeName + "_" + serviceName + "_" + method->get_name() + "Wrapper, (void *)this));\n";
        } else {
            m_implCodeStr += "    AddMethod(new ::urpc::internal::ServiceMethod(\"" +
                m_namespaceFullName + "::" + serviceName + "::" + method->get_name() +
                "\", URPC_HANDLER_RAW, " + rpcType + ", " +
                m_namespaceTypeName + "_" + serviceName + "_" + method->get_name() + "Wrapper, (void *)this));\n";
        }
    }

    return;
}

void CppUrpcDProcessor::generate_cpp(const shared_ptr<const ServiceDesc> service)
{
    std::string serviceName = service->get_name();

    // Service Constructor
    m_implCodeStr += serviceName + "::Service::~Service() {}\n\n";

    m_implCodeStr += serviceName + "::Service::Service() : ::urpc::Service() {\n";
    generate_add_method(service);
    if (m_err) {
        return;
    }
    m_implCodeStr += "}\n\n";

    m_implCodeStr += serviceName + "::Service::Service(::urpc::ServiceOption &option) : "
        "::urpc::Service(option) {\n";
    generate_add_method(service);
    if (m_err) {
        return;
    }
    m_implCodeStr += "}\n\n";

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