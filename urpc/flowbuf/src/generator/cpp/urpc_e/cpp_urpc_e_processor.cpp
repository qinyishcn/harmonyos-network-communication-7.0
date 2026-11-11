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

bool CppUrpcEProcessor::GenerateCode()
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

void CppUrpcEProcessor::generate_stream_stub(const shared_ptr<MethodDesc> method)
{
    bool clientS = method->is_stream(MethodDesc::TYPE_REQUEST);
    bool serverS = method->is_stream(MethodDesc::TYPE_REPLY);
    string rspName = CppCommon::get_service_reply_type(method);
    string methodName = method->get_name();
    string reqName = CppCommon::get_service_request_type(method);
    if (!clientS && serverS) {
        m_headCodeStr += "        ::urpc::ClientStreamReader<" +  rspName + "> *" + methodName +
            "(" + reqName + " *req);\n";
        m_headCodeStr += "        ::urpc::ClientStreamReader<" + rspName + "> *" + methodName +
            "(" + reqName + " *req, ::urpc::MessageOption &option);\n";
    }
}

void CppUrpcEProcessor::GenerateUnaryStub(const shared_ptr<const ServiceDesc> service)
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
        m_headCodeStr += "\n";
    }
    m_headCodeStr += "    };\n\n";
}

void CppUrpcEProcessor::generate_stream_service(const shared_ptr<MethodDesc> method)
{
    bool clientS = method->is_stream(MethodDesc::TYPE_REQUEST);
    bool serverS = method->is_stream(MethodDesc::TYPE_REPLY);
    if (!clientS && serverS) {
        m_headCodeStr += "        virtual ::urpc::Status " + method->get_name() + "(" +
            CppCommon::get_service_request_type(method) + " *req, ::urpc::ServerStreamWriter<" +
            CppCommon::get_service_reply_type(method) + "> *writer) = 0;\n";
    }
}

void CppUrpcEProcessor::generate_unary_service(const shared_ptr<const ServiceDesc> service)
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
                "Wrapper(urpc_sge_t *req, uint32_t req_sge_num, void *arg, void *ctx, uint64_t qh);\n";
        } else if (method->is_stream(MethodDesc::TYPE_REQUEST) || method->is_stream(MethodDesc::TYPE_REPLY)) {
            generate_stream_service(method);
            wrapper += "void " + m_namespaceTypeName + "_" + service->get_name() + "_" + method->get_name() +
                "Wrapper(urpc_sge_t *req, uint32_t req_sge_num, void *arg, void *ctx, uint64_t qh);\n";
        } else {
            m_headCodeStr += "        virtual ::urpc::Status " + method->get_name() + "(" +
                CppCommon::get_service_request_type(method) + " *req, " +
                CppCommon::get_service_reply_type(method) + " **rsp) = 0;\n";
            wrapper += "void " + m_namespaceTypeName + "_" + service->get_name() + "_" + method->get_name() +
                "Wrapper(urpc_sge_t *req, uint32_t req_sge_num, void *ctx, urpc_sge_t **rsp, uint32_t *rsp_sge_num);\n";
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

void CppUrpcEProcessor::generate_h(const shared_ptr<const ServiceDesc> service)
{
    std::string serviceName = service->get_name();
    m_headCodeStr += "class " + serviceName + " final {\n";
    m_headCodeStr += "public:\n";
    GenerateUnaryStub(service);
    generate_unary_service(service);
    m_headCodeStr += "\n";
}

void CppUrpcEProcessor::GenerateAsyncUnaryStubTag(const std::string& serviceName, const std::string& methodName,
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
    m_implCodeStr += "    std::string name = \"" + m_namespaceFullName + "::" + serviceName + "::" + methodName +
        "\";\n";
    m_implCodeStr += "    int32_t status = tag_->AsyncStubMethod(s_, name.c_str(), req, option);\n";
    m_implCodeStr += asyncUnaryStubTagEnd;

    m_implCodeStr += "::urpc::Status " + serviceName + "::Stub::Async" + methodName + "(" +
        reqName + " *req, ::urpc::AsyncClientUnaryTag *tag, ::urpc::MessageOption &option)\n";
    m_implCodeStr += asyncUnaryStubTagStart;
    m_implCodeStr += "    std::string name = \"" + m_namespaceFullName + "::" + serviceName + "::" + methodName +
        "\";\n";
    m_implCodeStr += "    int32_t status = tag_->AsyncStubMethod(s_, name.c_str(), req, option);\n";
    m_implCodeStr += asyncUnaryStubTagEnd;
}

void CppUrpcEProcessor::GenerateAsyncUnaryStubCq(const std::string& serviceName, const std::string& methodName,
    const std::string& reqName, const std::string& rspName, bool multiple)
{
    std::string cqStr = multiple ? "MultipleCompletionQueue" : "CompletionQueue";
    std::string asyncUnaryStubCqStart = R"({
    if (cq == nullptr) {
        ::urpc::internal::CHelper::LogWarn((char *) "CQ is nullptr.");
        return ::urpc::Status(-EINVAL);
    }
    ::urpc::internal::CompletionQueueInterface *cq_ = (::urpc::internal::CompletionQueueInterface *)cq;
    ::urpc::internal::RequestInfo req_info = {0};
    req_info.deserialize_ptr = new ::urpc::internal::WrapperDeserialize<)";
    asyncUnaryStubCqStart += rspName;
    asyncUnaryStubCqStart += R"(>();
    req_info.response_ptr = (::urpc::internal::GenericDeserialize **)rsp;
    req_info.status_ptr = user_status;
    req_info.user_ctx = user_ctx;
)";
    std::string asyncUnaryStubCqEnd = R"(    return ::urpc::Status(status);
}

)";
    m_implCodeStr += "::urpc::Status " + serviceName + "::Stub::Async" + methodName + "(" +
        reqName + " *req, " + rspName + " **rsp, " +
        "::urpc::" + cqStr + " *cq, void *user_ctx, ::urpc::Status *user_status)\n";
    m_implCodeStr += asyncUnaryStubCqStart;
    m_implCodeStr += "    ::urpc::MessageOption option(option_);\n";
    m_implCodeStr += "    int32_t status = cq_->AsyncStubMethod(s_, \"" +
        m_namespaceFullName + "::" + serviceName + "::" + methodName + "\", req, req_info, option);\n";
    m_implCodeStr += asyncUnaryStubCqEnd;

    m_implCodeStr += "::urpc::Status " + serviceName + "::Stub::Async" + methodName + "(" +
        reqName + " *req, " + rspName + " **rsp, " +
        "::urpc::" + cqStr + " *cq, void *user_ctx, ::urpc::Status *user_status, ::urpc::MessageOption &option)\n";
    m_implCodeStr += asyncUnaryStubCqStart;

    m_implCodeStr += "    option.set_user_ops(this->option_.get_user_ops());\n";
    m_implCodeStr += "    int32_t status = cq_->AsyncStubMethod(s_, \"" +
        m_namespaceFullName + "::" + serviceName + "::" + methodName + "\", req, req_info, option);\n";
    m_implCodeStr += asyncUnaryStubCqEnd;
}


void CppUrpcEProcessor::GenerateUnaryStub(const std::string& serviceName, const std::string& methodName,
    const std::string& reqName, const std::string& rspName)
{
    GenerateCommonUnaryStub(serviceName, methodName, reqName, rspName, false);
    GenerateCommonUnaryStub(serviceName, methodName, reqName, rspName, true);
}

void CppUrpcEProcessor::GenerateClientStreamingStub(const std::string serviceName,
    const std::string methodName, const std::string& reqName, const std::string& rspName)
{
    (void)serviceName;
    (void)methodName;
    (void)reqName;
    (void)rspName;
}

void CppUrpcEProcessor::GenerateServerStreamingStub(const std::string serviceName,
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

    headOp += "::urpc::ClientStreamReader<"  + rspName + "> *" + serviceName + "::Stub::" + methodName + "(" +
        reqName + " *req, ::urpc::MessageOption &option)\n";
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
        rspName + ">::Create(s_, req);\n";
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

    m_implCodeStr += head + tail + "\n";
    m_implCodeStr += headOp + tail + "\n";
}

void CppUrpcEProcessor::GenerateBidirectionalStreamingStub(const std::string serviceName,
    const std::string methodName, const std::string& reqName, const std::string& rspName)
{
    (void)serviceName;
    (void)methodName;
    (void)reqName;
    (void)rspName;
}

void CppUrpcEProcessor::generate_stream_stub(const std::string& serviceName,
    const shared_ptr<const MethodDesc> method, const std::string& reqName, const std::string& rspName)
{
    bool clientS = method->is_stream(MethodDesc::TYPE_REQUEST);
    bool serverS = method->is_stream(MethodDesc::TYPE_REPLY);
    if (clientS && !serverS) {
        GenerateClientStreamingStub(serviceName, method->get_name(), reqName, rspName);
    } else if (!clientS && serverS) {
        GenerateServerStreamingStub(serviceName, method->get_name(), reqName, rspName);
    } else if (clientS && serverS) {
        GenerateBidirectionalStreamingStub(serviceName, method->get_name(), reqName, rspName);
    }
}

void CppUrpcEProcessor::GenerateAsyncUnaryWrapper(const std::string& serviceName,
    const std::string& methodName, const std::string& reqName, const std::string& rspName)
{
    m_implCodeStr += "extern \"C\" void " + m_namespaceTypeName + "_" + serviceName + "_" + methodName +
        "Wrapper(urpc_sge_t *req, uint32_t req_sge_num, void *arg, void *ctx)\n";
    m_implCodeStr += "{\n";
    m_implCodeStr += "    " + serviceName + "::Service *service = (" + serviceName + "::Service *)arg;\n";
    m_implCodeStr += "\n";
    m_implCodeStr += "    std::string name = \"" + m_namespaceFullName + "::" + serviceName + "::" + methodName +
        "\";\n";
    m_implCodeStr += "    flowbuf_sge_t req_sge[URPC_SGE_NUM] = {0};\n";
    m_implCodeStr += "    urpc_sgl_t req_sgl = {.sge = req_sge, .sge_num = req_sge_num};\n";
    m_implCodeStr += "    for (uint32_t i = 0; i < req_sgl.sge_num; i++) {\n";
    m_implCodeStr += "        req_sgl.sge[i].addr = req[i].addr;\n";
    m_implCodeStr += "        req_sgl.sge[i].length = req[i].length;\n";
    m_implCodeStr += "        req_sgl.sge[i].flag = req[i].flag;\n";
    m_implCodeStr += "    }\n";
    m_implCodeStr += "    ::urpc::internal::CHelper::FreeSge(req);\n";
    m_implCodeStr += "    req_sgl.sge[0].addr += urpc_hdr_size_get(URPC_REQ, 0) +"
        " urpc_ext_hdr_size_get(URPC_REQ, FUNC_DEF_GENERAL, 0);\n";
    m_implCodeStr += "    req_sgl.sge[0].length -= urpc_hdr_size_get(URPC_REQ, 0) +"
        " urpc_ext_hdr_size_get(URPC_REQ, FUNC_DEF_GENERAL, 0);\n";
    m_implCodeStr += "    " + reqName + "*r = " + reqName + "::deserialize(&req_sgl);\n";
    m_implCodeStr += "    if (r == nullptr) {\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::FreeSglAddr(&req_sgl);\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to deserialize " + reqName;
    m_implCodeStr += " in [" + serviceName + "::" + methodName + "].\");\n";
    m_implCodeStr += "        return;\n";
    m_implCodeStr += "    }\n\n";
    m_implCodeStr += "    ::urpc::AsyncServerUnaryWriter<" + rspName +
        "> *writer = ::urpc::internal::AsyncServerUnaryWriterBuilder<" + rspName + ">::Create(ctx, name, option);\n";
    m_implCodeStr += "    if (writer == nullptr) {\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::FreeSglAddr(&req_sgl);\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to create writer";
    m_implCodeStr += " in [" + serviceName + "::" + methodName + "].\");\n";
    m_implCodeStr += "        return;\n";
    m_implCodeStr += "    }\n";
    m_implCodeStr += "    service->" + methodName + "(r, writer);\n";
    m_implCodeStr += "}\n\n";
}

void CppUrpcEProcessor::GenerateClientStreamingWrapper(const std::string& serviceName,
    const std::string& methodName, const std::string& reqName, const std::string& rspName)
{
    (void)reqName;
    (void)rspName;
    m_implCodeStr += "extern \"C\" void " + m_namespaceTypeName + "_" + serviceName + "_" + methodName +
        "Wrapper(urpc_sge_t *req, uint32_t req_sge_num, void *ctx, urpc_sge_t **rsp, uint32_t *rsp_sge_num)\n";
    m_implCodeStr += "{\n";
    m_implCodeStr += "}\n\n";
}

void CppUrpcEProcessor::GenerateServerStreamingWrapper(const std::string& serviceName,
    const std::string& methodName, const std::string& reqName, const std::string& rspName)
{
    m_implCodeStr += "extern \"C\" void " + m_namespaceTypeName + "_" + serviceName + "_" + methodName +
        "Wrapper(urpc_sge_t *req, uint32_t req_sge_num, void *arg, void *ctx, uint64_t qh)\n";
    m_implCodeStr += "{\n";
    m_implCodeStr += "    " + serviceName + "::Service *service = (" + serviceName + "::Service *)arg;\n";
    m_implCodeStr += "    ::urpc::ServerStreamWriter<" + rspName + "> *writer = nullptr;\n";
    m_implCodeStr += "    flowbuf_sge_t req_sge[URPC_SGE_NUM] = {0};\n";
    m_implCodeStr += "    urpc_sgl_t req_sgl = {.sge = req_sge, .sge_num = req_sge_num};\n";
    m_implCodeStr += "    for (uint32_t i = 0; i < req_sgl.sge_num; i++) {\n";
    m_implCodeStr += "        req_sgl.sge[i].addr = req[i].addr;\n";
    m_implCodeStr += "        req_sgl.sge[i].length = req[i].length;\n";
    m_implCodeStr += "        req_sgl.sge[i].flag = req[i].flag;\n";
    m_implCodeStr += "    }\n";
    m_implCodeStr += "    ::urpc::internal::CHelper::FreeSge(req);\n";
    m_implCodeStr += "    req_sgl.sge[0].addr += urpc_hdr_size_get(URPC_REQ, 0) +"
        " urpc_ext_hdr_size_get(URPC_REQ, FUNC_DEF_GENERAL, 0);\n";
    m_implCodeStr += "    req_sgl.sge[0].length -= urpc_hdr_size_get(URPC_REQ, 0) +"
        " urpc_ext_hdr_size_get(URPC_REQ, FUNC_DEF_GENERAL, 0);\n";
    m_implCodeStr += "    " + reqName + " *r = " + reqName + "::deserialize(&req_sgl);\n";
    m_implCodeStr += "    if (r == nullptr) {\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::FreeSglAddr(&req_sgl);\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to deserialize " + reqName;
    m_implCodeStr += " in [" + serviceName + "::" + methodName + "].\");\n";
    m_implCodeStr += "        return;\n";
    m_implCodeStr += "    }\n\n";
    m_implCodeStr += "    std::string name = \"" + m_namespaceFullName + "::" + serviceName + "::" +
        methodName + "\";\n";
    m_implCodeStr += "    writer = ::urpc::internal::ServerStreamWriterBuilder<" + rspName + ">::Create(ctx, qh);\n";
    m_implCodeStr += "    if (writer == nullptr) {\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::FreeSglAddr(&req_sgl);\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to create writer";
    m_implCodeStr += " in [" + serviceName + "::" + methodName + "].\");\n";
    m_implCodeStr += "        return;\n";
    m_implCodeStr += "    }\n";
    m_implCodeStr += "    service->" + methodName + "(r, writer);\n";
    m_implCodeStr += "}\n\n";
}

void CppUrpcEProcessor::GenerateBidirectionalStreamingWrapper(const std::string& serviceName,
    const std::string& methodName, const std::string& reqName, const std::string& rspName)
{
    (void)reqName;
    (void)rspName;
    m_implCodeStr += "extern \"C\" void " + m_namespaceTypeName + "_" + serviceName + "_" + methodName +
        "Wrapper(urpc_sge_t *req, uint32_t req_sge_num, void *ctx, urpc_sge_t **rsp, uint32_t *rsp_sge_num)\n";
    m_implCodeStr += "{\n";
    m_implCodeStr += "}\n\n";
}

void CppUrpcEProcessor::generate_stream_wrapper(const std::string& serviceName,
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

void CppUrpcEProcessor::GenerateUnaryWrapper(const std::string& serviceName,
    const std::string& methodName, const std::string& reqName, const std::string& rspName)
{
    m_implCodeStr += "extern \"C\" void " + m_namespaceTypeName + "_" + serviceName + "_" + methodName +
        "Wrapper(urpc_sge_t *req, uint32_t req_sge_num, void *ctx, urpc_sge_t **rsp, uint32_t *rsp_sge_num)\n";
    m_implCodeStr += "{\n";
    m_implCodeStr += "    " + serviceName + "::Service *service = (" + serviceName;
    m_implCodeStr += "::Service *)ctx;\n\n";
    m_implCodeStr += "    flowbuf_sge_t req_sge[URPC_SGE_NUM];\n";
    m_implCodeStr += "    urpc_sgl_t req_sgl = {.sge = req_sge, .sge_num = req_sge_num};\n";
    m_implCodeStr += "    for (uint32_t i = 0; i < req_sgl.sge_num; i++) {\n";
    m_implCodeStr += "        req_sgl.sge[i].addr = req[i].addr;\n";
    m_implCodeStr += "        req_sgl.sge[i].length = req[i].length;\n";
    m_implCodeStr += "        req_sgl.sge[i].flag = req[i].flag;\n";
    m_implCodeStr += "    }\n";
    m_implCodeStr += "    ::urpc::internal::CHelper::FreeSge(req);\n\n";
    m_implCodeStr += "    req_sgl.sge[0].addr += urpc_hdr_size_get(URPC_REQ, 0) +"
        " urpc_ext_hdr_size_get(URPC_REQ, FUNC_DEF_GENERAL, 0);\n";
    m_implCodeStr += "    req_sgl.sge[0].length -= urpc_hdr_size_get(URPC_REQ, 0) +"
        " urpc_ext_hdr_size_get(URPC_REQ, FUNC_DEF_GENERAL, 0);\n";
    m_implCodeStr += "    " + reqName + " *r = " + reqName + "::deserialize(&req_sgl);\n";
    m_implCodeStr += "    if (r == nullptr) {\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::FreeSglAddr(&req_sgl);\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to deserialize " + reqName;
    m_implCodeStr += " in [" + serviceName + "::" + methodName + "].\");\n";
    m_implCodeStr += "        *rsp = nullptr;\n";
    m_implCodeStr += "        *rsp_sge_num = 0;\n";
    m_implCodeStr += "        return;\n";
    m_implCodeStr += "    }\n\n";
    m_implCodeStr += "    " + rspName + " *rsp_ = nullptr;\n";
    m_implCodeStr += "    ::urpc::Status status = service->" + methodName + "(r, &rsp_);\n";
    m_implCodeStr += "    if (!status.ok() || rsp_ == nullptr) {\n";
    m_implCodeStr += "        *rsp = nullptr;\n";
    m_implCodeStr += "        *rsp_sge_num = 0;\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::LogWarn((char *)\"" + methodName + " return error.\");\n";
    m_implCodeStr += "        return;\n";
    m_implCodeStr += "    }\n\n";
    m_implCodeStr += "    flowbuf_sge_t rsp_sge[URPC_SGE_NUM];\n";
    m_implCodeStr += "    urpc_sgl_t rsp_sgl = {.sge = rsp_sge};\n";
    m_implCodeStr += "    rsp_->serialize((void *)&rsp_sgl);\n";
    m_implCodeStr += "    rsp_sgl.sge[0].addr -= urpc_hdr_size_get(URPC_RSP, 0) +"
        " urpc_ext_hdr_size_get(URPC_RSP, FUNC_DEF_GENERAL, 0);\n";
    m_implCodeStr += "    rsp_sgl.sge[0].length += urpc_hdr_size_get(URPC_RSP, 0) +"
        " urpc_ext_hdr_size_get(URPC_RSP, FUNC_DEF_GENERAL, 0);\n";
    m_implCodeStr += "    ::urpc::internal::CHelper::GetSgesWithSgl(&rsp_sgl, rsp, rsp_sge_num);\n";
    m_implCodeStr += "}\n\n";
}

void CppUrpcEProcessor::generate_method(const shared_ptr<const ServiceDesc> service,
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

void CppUrpcEProcessor::generate_add_method(const shared_ptr<const ServiceDesc> service)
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
                "\", URPC_HANDLER_ASYNC, " + rpcType + ", " +
                m_namespaceTypeName + "_" + serviceName + "_" + method->get_name() + "Wrapper, (void *)this));\n";
        } else {
            m_implCodeStr += "    AddMethod(new ::urpc::internal::ServiceMethod(\"" +
                m_namespaceFullName + "::" + serviceName + "::" + method->get_name() +
                "\", " + rpcType + ", " +
                m_namespaceTypeName + "_" + serviceName + "_" + method->get_name() + "Wrapper, (void *)this));\n";
        }
    }

    return;
}

void CppUrpcEProcessor::generate_cpp(const shared_ptr<const ServiceDesc> service)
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

void CppUrpcEProcessor::GenerateCommonUnaryStub(const std::string& serviceName, const std::string& methodName,
    const std::string& reqName, const std::string& rspName, bool withOption)
{
    std::string optionStr = withOption ? ", ::urpc::MessageOption &option" : "";
    m_implCodeStr += "::urpc::Status " + serviceName + "::Stub::" + methodName + "(" +
        reqName + " *req, " + rspName + " **rsp" + optionStr + ")\n";
    m_implCodeStr += "{\n";
    m_implCodeStr += "    int32_t status;\n";
    m_implCodeStr += "    urpc_sgl_t rsp_sgl;\n";
    m_implCodeStr += "    if (rsp == nullptr) {\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::LogWarn((char *)\"Response is nullptr.\");\n";
    m_implCodeStr += "        return ::urpc::Status(-1);\n";
    m_implCodeStr += "    }\n\n";

    optionStr = withOption ? ", option" : "";
    m_implCodeStr += "    status = StubMethod(\"" + m_namespaceFullName + "::" + serviceName + "::" + methodName +
        "\", req, &rsp_sgl" + optionStr + ");\n";
    m_implCodeStr += "    if (status != 0) {\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::LogWarn((char *)\"Error status.\");\n";
    m_implCodeStr += "        return ::urpc::Status(status);\n";
    m_implCodeStr += "    }\n\n";
    m_implCodeStr += "    *rsp = " + rspName + "::deserialize((void *)&rsp_sgl);\n";
    m_implCodeStr += "    if (*rsp == nullptr) {\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::FreeSgl(&rsp_sgl);\n";
    m_implCodeStr += "        ::urpc::internal::CHelper::LogWarn((char *)\"Failed to deserialize " + rspName;
    m_implCodeStr += " in [" + serviceName + "::" + methodName + "].\");\n";
    m_implCodeStr += "        return ::urpc::Status(-1);\n";
    m_implCodeStr += "    }\n";
    m_implCodeStr += "    ::urpc::internal::CHelper::FreeConvertSge(rsp_sgl.sge);\n\n";
    m_implCodeStr += "    return ::urpc::Status::OK;\n";
    m_implCodeStr += "}\n\n";
}
}
}