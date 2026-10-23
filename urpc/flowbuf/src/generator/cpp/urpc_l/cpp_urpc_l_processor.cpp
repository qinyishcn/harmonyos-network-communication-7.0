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

#include "cpp_urpc_l_processor.h"
#include <string>
#include <algorithm>
#include "cpp_common.h"
#include "flowbuf_common.h"
#include "flowbuf_descriptor.h"

using namespace std;
namespace flowbuf {
namespace urpc_l {

constexpr int32_t FILE_BEGIN = 0;
constexpr int32_t FILE_END = 1;

enum class METHOD_TYPE {
    DEFAULT = 0,
    REQUEST_STREAM,
    RESPONSE_STREAM,
    BIDIRECTIONAL_STREAM,
    REQUEST_RAW,
    RESPONSE_RAW,
    BIDIRECTIONAL_RAW,
};

static METHOD_TYPE CheckMethodType(const shared_ptr<MethodDesc> md)
{
    if (md->is_stream(MethodDesc::TYPE_REQUEST) && md->is_stream(MethodDesc::TYPE_REPLY)) {
        return METHOD_TYPE::BIDIRECTIONAL_STREAM;
    }
    if (md->is_stream(MethodDesc::TYPE_REQUEST)) {
        return METHOD_TYPE::REQUEST_STREAM;
    }
    if (md->is_stream(MethodDesc::TYPE_REPLY)) {
        return METHOD_TYPE::RESPONSE_STREAM;
    }
    if (md->has_raw(MethodDesc::TYPE_REQUEST) && md->has_raw(MethodDesc::TYPE_REPLY)) {
        return METHOD_TYPE::BIDIRECTIONAL_RAW;
    }
    if (md->has_raw(MethodDesc::TYPE_REQUEST)) {
        return METHOD_TYPE::REQUEST_RAW;
    }
    if (md->has_raw(MethodDesc::TYPE_REPLY)) {
        return METHOD_TYPE::RESPONSE_RAW;
    }

    return METHOD_TYPE::DEFAULT;
}

bool CppUrpcLProcessor::generate_code()
{
    m_file_name = m_file->get_name();
    m_package = m_file->get_package();

    generate_conditional_compilation_macros(FILE_BEGIN);
    generate_includes(m_file);
    generate_namespace(FILE_BEGIN);
    generate_tool_func_cpp();
    generate_base_class();

    for (uint32_t i = 0; i < m_file->service_count(); i++) {
        shared_ptr<ServiceDesc> service = m_file->lookup_service(i);
        generate_h(service);
        generate_cpp(service);
        if (m_err) {
            break;
        }
    }

    generate_namespace(FILE_END);
    generate_conditional_compilation_macros(FILE_END);

    return !m_err;
}

static string GetCallbackFuncDefintion(const shared_ptr<MethodDesc> md)
{
    string outStr;
    string mdName = md->get_name();
    string outputMsgName = CppCommon::get_service_reply_type(md);
    METHOD_TYPE type = CheckMethodType(md);
    if (type == METHOD_TYPE::REQUEST_RAW || type == METHOD_TYPE::RESPONSE_RAW ||
        type == METHOD_TYPE::BIDIRECTIONAL_RAW) {
        outStr += "using " + mdName + "CallbackType = int32_t(*)(" + outputMsgName +
            " *reply, Urpc::UrpcCtx ctx, int32_t status);\n";
    }
    return outStr;
}

static string GetAllCallbackFuncDefintion(const shared_ptr<ServiceDesc> sd)
{
    string outStr;
    for (uint32_t i = 0; i < sd->method_count(); i++) {
        shared_ptr<MethodDesc> md = sd->lookup_method(i);
        outStr += GetCallbackFuncDefintion(md);
    }
    return outStr;
}

void CppUrpcLProcessor::generate_h(const shared_ptr<ServiceDesc> sd)
{
    string sdName = sd->get_name();
    m_head_code_str += GetAllCallbackFuncDefintion(sd);
    m_head_code_str += "\n";
    m_head_code_str += "class " + sdName + " {\n";
    m_head_code_str += "public:\n";
    generate_stub_h(sd);
    generate_service_h(sd);
    m_head_code_str += "};\n";
}

static string get_stub_method_h(const shared_ptr<MethodDesc> md)
{
    string outStr;
    string mdName = md->get_name();
    string inputMsgName = CppCommon::get_service_request_type(md);
    string outputMsgName = CppCommon::get_service_reply_type(md);
    METHOD_TYPE type = CheckMethodType(md);
    if (type == METHOD_TYPE::DEFAULT) {
        outStr += "        int32_t " + mdName + "(" + inputMsgName + " *req, " + outputMsgName +
            " **reply);\n";
        outStr += "        int32_t Async" + mdName + "(" + inputMsgName +
            " *req, AsyncClientUnaryTag *tag);\n";
        outStr += "        int32_t Callback" + mdName + "(" + inputMsgName + " *req);\n";
    } else if (type == METHOD_TYPE::REQUEST_STREAM) {
        outStr += "        ClientStreamWriter<" + inputMsgName + ", " + outputMsgName + "> *" + mdName
            + "(" + outputMsgName + " **reply);\n";
    } else if (type == METHOD_TYPE::RESPONSE_STREAM) {
        outStr += "        ClientStreamReader<" + outputMsgName + "> *" + mdName + "(" + inputMsgName
            + " *req);\n";
    } else if (type == METHOD_TYPE::BIDIRECTIONAL_STREAM) {
        outStr += "        ClientStreamReaderWriter<" + inputMsgName + ", " + outputMsgName + "> *" +
            mdName + "();\n";
    } else if (type == METHOD_TYPE::REQUEST_RAW || type == METHOD_TYPE::RESPONSE_RAW ||
        type == METHOD_TYPE::BIDIRECTIONAL_RAW) {
        outStr += "        int32_t " + mdName + "(" + inputMsgName + " *req, " + outputMsgName +
            " **reply);\n";
        outStr += "        int32_t " + mdName + "(" + inputMsgName + " *req, " + outputMsgName +
            " **reply, const Urpc::MessageOption &option);\n";
        outStr += "        int32_t " + mdName + "(" + inputMsgName + " *req, " + outputMsgName +
            " **reply, int32_t requestId);\n";
        outStr += "        int32_t Callback" + mdName + "(" + inputMsgName + " *req, " + mdName +
            "CallbackType func, void *userCtx);\n";
        outStr += "        int32_t Callback" + mdName + "(" + inputMsgName + " *req, " + mdName +
            "CallbackType func, void *userCtx, const Urpc::MessageOption &option);\n";
        outStr += "        int32_t Callback" + mdName + "(" + inputMsgName + " *req, " + mdName +
            "CallbackType func, void *userCtx, int32_t requestId);\n";
    }
    return outStr;
}

static string get_stub_method_callback_h(const shared_ptr<MethodDesc> md)
{
    string outStr;
    string mdName = md->get_name();
    string outputMsgName = CppCommon::get_service_reply_type(md);
    METHOD_TYPE type = CheckMethodType(md);
    if (type == METHOD_TYPE::DEFAULT) {
        outStr += "        virtual int32_t " + mdName + "Callback(" + outputMsgName +
            " *reply, int32_t requestId, int32_t status) = 0;\n";
        outStr += "        static int32_t " + mdName + "CallbackByBuffer" +
            "(const uint8_t *buffer, uint32_t len, void *arg, int32_t requestId, int32_t status);\n";
    } else if (type == METHOD_TYPE::REQUEST_RAW || type == METHOD_TYPE::RESPONSE_RAW ||
        type == METHOD_TYPE::BIDIRECTIONAL_RAW) {
        outStr += "        static int32_t " + mdName + "CallbackByBuffer" +
            "(const uint8_t *buffer, uint32_t len, void *arg, int32_t requestId, int32_t status);\n";
    }
    return outStr;
}

void CppUrpcLProcessor::generate_stub_h(const shared_ptr<ServiceDesc> sd)
{
    m_head_code_str += "    class Stub : public Urpc::Stub {\n";
    m_head_code_str += "    public:\n";
    m_head_code_str += "        Stub();\n";
    m_head_code_str += "        virtual ~Stub();\n";
    for (uint32_t i = 0; i < sd->method_count(); i++) {
        shared_ptr<MethodDesc> md = sd->lookup_method(i);
        m_head_code_str += get_stub_method_h(md);
    }
    m_head_code_str += "\n";
    m_head_code_str += "    private:\n";
    for (uint32_t i = 0; i < sd->method_count(); i++) {
        shared_ptr<MethodDesc> md = sd->lookup_method(i);
        m_head_code_str += get_stub_method_callback_h(md);
    }
    m_head_code_str += "    };\n";
}

static string get_service_method_h(const shared_ptr<MethodDesc> md)
{
    string outStr;
    string mdName = md->get_name();
    string inputMsgName = CppCommon::get_service_request_type(md);
    string outputMsgName = CppCommon::get_service_reply_type(md);
    METHOD_TYPE type = CheckMethodType(md);
    if (type == METHOD_TYPE::DEFAULT || type == METHOD_TYPE::REQUEST_RAW) {
        outStr += "        virtual int32_t " + mdName + "(" + inputMsgName + " &req, " +
            outputMsgName + " &reply, flowbuf::Flowbuffer *fb) = 0;\n";
    } else if (type == METHOD_TYPE::REQUEST_STREAM) {
        outStr += "        virtual int32_t " + mdName + "(ServerStreamReader<" + inputMsgName +
            "> *reader, " + outputMsgName + " &reply, flowbuf::Flowbuffer *fb) = 0;\n";
    } else if (type == METHOD_TYPE::RESPONSE_STREAM) {
        outStr += "        virtual int32_t " + mdName + "(" + inputMsgName +
            " &req, ServerStreamWriter<" + outputMsgName + "> *writer) = 0;\n";
    } else if (type ==  METHOD_TYPE::BIDIRECTIONAL_STREAM) {
        outStr += "        virtual int32_t " + mdName + "(ServerStreamReaderWriter<" + inputMsgName +
            ", " + outputMsgName + "> *rw) = 0;\n";
    }
    if (type != METHOD_TYPE::RESPONSE_RAW && type != METHOD_TYPE::BIDIRECTIONAL_RAW) {
        outStr += "        static void " + mdName +
            "ByBuffer(const UrpcInParam *inParam, UrpcOutParam *outParam, void *arg);\n";
    }

    return outStr;
}

void CppUrpcLProcessor::generate_service_h(const shared_ptr<ServiceDesc> sd)
{
    m_head_code_str += R"(    class Service : public Urpc::Service {
    public:
        Service();

    private:
)";
    for (uint32_t i = 0; i < sd->method_count(); i++) {
        shared_ptr<MethodDesc> md = sd->lookup_method(i);
        m_head_code_str += get_service_method_h(md);
    }
    m_head_code_str += "    };\n";
}

void CppUrpcLProcessor::generate_cpp(const shared_ptr<ServiceDesc> sd)
{
    generate_service_cpp(sd);
    generate_stub_cpp(sd);
}

void CppUrpcLProcessor::generate_stub_cpp(const shared_ptr<ServiceDesc> sd)
{
    generate_stub_method_cpp(sd);
    generate_stub_constructor_cpp(sd);
}

void CppUrpcLProcessor::generate_service_cpp(const shared_ptr<ServiceDesc> sd)
{
    generate_service_constructor_cpp(sd);
    generate_service_method_cpp(sd);
}

static string GetStubFuncInfoListSnip(const shared_ptr<MethodDesc> &md, uint32_t index)
{
    std::string outStr;
    std::string mdName = md->get_name();
    outStr += "    {\"" + mdName + "\", " + to_string(index) + "}";
    return outStr;
}

void CppUrpcLProcessor::generate_stub_constructor_cpp(const shared_ptr<ServiceDesc> sd)
{
    string sdName = sd->get_name();
    string outStr;

    outStr += "std::vector<UrpcFunctionInfo> g_funcInfoList = {\n";
    for (uint32_t i = 0; i < sd->method_count(); i++) {
        shared_ptr<MethodDesc> md = sd->lookup_method(i);
        outStr += GetStubFuncInfoListSnip(md, i);
        if (i < (sd->method_count() - 1)) {
            outStr += ",\n";
        } else {
            outStr += "\n";
        }
    }
    outStr += "};\n";
    outStr += "\n";
    outStr += sdName + "::Stub::Stub()\n";
    outStr += "{\n";
    outStr += "    UrpcRegisterServiceInfo(&g_funcInfoList[0], (uint32_t)g_funcInfoList.size());\n";
    outStr += "}\n";
    outStr += "\n";
    outStr += "" + sdName + "::Stub::~Stub()\n";
    outStr += "{\n";
    outStr += "    Cancel();\n";
    outStr += "}\n";
    outStr += "\n";

    m_impl_code_str += outStr;
}

static string GetStubSyncStub(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    string outStr;
    string sdName = sd->get_name();
    string mdName = md->get_name();
    string inputMsgName = CppCommon::get_service_request_type(md);
    string outputMsgName = CppCommon::get_service_reply_type(md);

    outStr +=
        "int32_t " + sdName + "::Stub::" + mdName + "(" + inputMsgName + " *req, " + outputMsgName + " **reply)\n";
    outStr += "{\n";
    outStr += "    if (req == nullptr || reply == nullptr) {\n";
    outStr += "        return URPC_RETURN_ERROR;\n";
    outStr += "    }\n";
    outStr += "    FlowbufSgl requestSgl = req->serialize();\n";
    outStr += "    StubRequest stubRequest = {\n";
    outStr += "        .buf = (uint8_t *)requestSgl.sge[0].addr,\n";
    outStr += "        .len = (uint32_t)requestSgl.sge[0].length,\n";
    outStr += "        .funcName = \"" + mdName + "\"\n";
    outStr += "    };\n";
    outStr += "    StubReply stubReply;\n";
    outStr += "    int32_t ret = SyncCall(stubRequest, stubReply);\n";
    outStr += "    if (ret != URPC_RETURN_SUCCESS) {\n";
    outStr += "        return ret;\n";
    outStr += "    }\n";
    outStr += "    *reply = deserialize<" + outputMsgName +
        ">((uint8_t *)stubReply.buf, (const uint32_t)stubReply.len);\n";
    outStr += "    if (*reply == nullptr) {\n";
    outStr += "        free((void *)stubReply.buf);\n";
    outStr += "        return URPC_RETURN_ERROR;\n";
    outStr += "    }\n";
    outStr += "    return URPC_RETURN_SUCCESS;\n";
    outStr += "}\n";
    outStr += "\n";

    return outStr;
}

static string GetStubAsyncStub(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    string outStr;
    string sdName = sd->get_name();
    string mdName = md->get_name();
    string inputMsgName = CppCommon::get_service_request_type(md);

    outStr +=
        "int32_t " + sdName + "::Stub::Async" + mdName + "(" + inputMsgName + " *req, AsyncClientUnaryTag *tag)\n";
    outStr += "{\n";
    outStr += "    if (req == nullptr || tag == nullptr) {\n";
    outStr += "        return URPC_RETURN_ERROR;\n";
    outStr += "    }\n";
    outStr += "    FlowbufSgl requestSgl = req->serialize();\n";
    outStr += "    StubRequest stubRequest = {\n";
    outStr += "        .buf = (uint8_t *)requestSgl.sge[0].addr,\n";
    outStr += "        .len = (uint32_t)requestSgl.sge[0].length,\n";
    outStr += "        .funcName = \"" + mdName + "\"\n";
    outStr += "    };\n";
    outStr += "    int32_t ret = AsyncCall(stubRequest, *(AsyncClientTag *)tag);\n";
    outStr += "    if (ret != URPC_RETURN_SUCCESS) {\n";
    outStr += "        return ret;\n";
    outStr += "    }\n";
    outStr += "    return URPC_RETURN_SUCCESS;\n";
    outStr += "}\n";
    outStr += "\n";

    return outStr;
}

static string GetStubCallbackStub(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    string outStr;
    string sdName = sd->get_name();
    string mdName = md->get_name();
    string inputMsgName = CppCommon::get_service_request_type(md);
    outStr += "int32_t " + sdName + "::Stub::Callback" + mdName + "(" + inputMsgName + " *req)\n";
    outStr += "{\n";
    outStr += "    if (req == nullptr) {\n";
    outStr += "        return URPC_RETURN_ERROR;\n";
    outStr += "    }\n";
    outStr += "    FlowbufSgl requestSgl = req->serialize();\n";
    outStr += "    StubRequest stubRequest = {\n";
    outStr += "        .buf = (uint8_t *)requestSgl.sge[0].addr,\n";
    outStr += "        .len = (uint32_t)requestSgl.sge[0].length,\n";
    outStr += "        .funcName = \"" + mdName + "\"\n";
    outStr += "    };\n";
    outStr += "    return CallbackCall(stubRequest, " + mdName + "CallbackByBuffer);\n";
    outStr += "}\n";
    outStr += "\n";

    return outStr;
}

static string GetStubCallbackStubCallback(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    string outStr;
    string sdName = sd->get_name();
    string mdName = md->get_name();
    string outputMsgName = CppCommon::get_service_reply_type(md);
    outStr += "int32_t " + sdName + "::Stub::" + mdName +
        "CallbackByBuffer(const uint8_t *buffer, uint32_t len, void *arg, int32_t requestId, int32_t status)\n";
    outStr += "{\n";
    outStr += "    int32_t ret;\n";
    outStr += "    if (arg == nullptr) {\n";
    outStr += "        return -1;\n";
    outStr += "    }\n";
    outStr += "    " + sdName + "::Stub *stubObj = dynamic_cast<" + sdName + "::Stub *>((Urpc::Stub *)arg);\n";
    outStr += "    FlowbufSgl replySgl = {{{.addr = (uint64_t)buffer, .length = (uint32_t)len}}, 1};\n";
    outStr += "    " + outputMsgName + " *fbReply = " + outputMsgName +
        "::deserialize(&replySgl);\n";
    outStr += "    if (fbReply == nullptr && status == URPC_RETURN_SUCCESS) {\n";
    outStr += "        ret = stubObj->" + mdName + "Callback(fbReply, requestId, URPC_RETURN_ERROR);\n";
    outStr += "    } else {\n";
    outStr += "        ret = stubObj->" + mdName + "Callback(fbReply, requestId, status);\n";
    outStr += "    }\n";
    outStr += "    if (ret != 0) {\n";
    outStr += "        return ret;\n";
    outStr += "    }\n";
    outStr += "    return 0;\n";
    outStr += "}\n";
    outStr += "\n";

    return outStr;
}

static string GetStubResponseStreamStub(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    string outStr;
    string sdName = sd->get_name();
    string mdName = md->get_name();
    string inputMsgName = CppCommon::get_service_request_type(md);
    string outputMsgName = CppCommon::get_service_reply_type(md);

    outStr += "ClientStreamReader<" + outputMsgName + "> *" + sdName + "::Stub::" + mdName + "(" + inputMsgName +
        " *req)\n";
    outStr += "{\n";
    outStr += "    if (req == nullptr) {\n";
    outStr += "        return nullptr;\n";
    outStr += "    }\n";
    outStr += "    FlowbufSgl requestSgl = req->serialize();\n";
    outStr += "    StubRequest stubRequest = {\n";
    outStr += "        .buf = (uint8_t *)requestSgl.sge[0].addr,\n";
    outStr += "        .len = (uint32_t)requestSgl.sge[0].length,\n";
    outStr += "        .funcName = \"" + mdName + "\"\n";
    outStr += "    };\n";
    outStr += "    ClientStream *stream = StreamCall();\n";
    outStr += "    if (stream->Start(stubRequest) != 0) {\n";
    outStr += "        delete stream;\n";
    outStr += "        return nullptr;\n";
    outStr += "    }\n";
    outStr += "    return new ClientStreamReader<" + outputMsgName + ">(stream);\n";
    outStr += "}\n";
    outStr += "\n";

    return outStr;
}

static string GetStubRequestStreamStub(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    string outStr;
    string sdName = sd->get_name();
    string mdName = md->get_name();
    string inputMsgName = CppCommon::get_service_request_type(md);
    string outputMsgName = CppCommon::get_service_reply_type(md);

    outStr += "ClientStreamWriter<" + inputMsgName + ", " + outputMsgName + "> *" + sdName + "::Stub::" + mdName +
        "(" + outputMsgName + " **reply)\n";
    outStr += "{\n";
    outStr += "    if (reply == nullptr) {\n";
    outStr += "        return nullptr;\n";
    outStr += "    }\n";
    outStr += "    std::string funcName = \"" + mdName + "\";\n";
    outStr += "    ClientStream *stream = StreamCall();\n";
    outStr += "    if (stream->Start(funcName) != 0) {\n";
    outStr += "        delete stream;\n";
    outStr += "        return nullptr;\n";
    outStr += "    }\n";
    outStr += "    return new ClientStreamWriter<" + inputMsgName + ", " + outputMsgName + ">(reply, stream);\n";
    outStr += "}\n";
    outStr += "\n";

    return outStr;
}

static string GetStubBidirectionalStreamStub(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    string outStr;
    string sdName = sd->get_name();
    string mdName = md->get_name();
    string inputMsgName = CppCommon::get_service_request_type(md);
    string outputMsgName = CppCommon::get_service_reply_type(md);

    outStr += "ClientStreamReaderWriter<" + inputMsgName + ", " + outputMsgName + "> *" + sdName + "::Stub::" +
        mdName + "()\n";
    outStr += "{\n";
    outStr += "    std::string funcName = \"" + mdName + "\";\n";
    outStr += "    ClientStream *stream = StreamCall();\n";
    outStr += "    if (stream->Start(funcName) != 0) {\n";
    outStr += "        delete stream;\n";
    outStr += "        return nullptr;\n";
    outStr += "    }\n";
    outStr += "    return new ClientStreamReaderWriter<" + inputMsgName + ", " + outputMsgName + ">(stream);\n";
    outStr += "}\n";
    outStr += "\n";

    return outStr;
}

static string GetStubRequestRawStub(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    string outStr;
    string sdName = sd->get_name();
    string mdName = md->get_name();
    string inputMsgName = CppCommon::get_service_request_type(md);
    string outputMsgName = CppCommon::get_service_reply_type(md);

    outStr +=
        "int32_t " + sdName + "::Stub::" + mdName + "(" + inputMsgName + " *req, " + outputMsgName + " **reply)\n";
    outStr += "{\n";
    outStr += "    MessageOption option;\n";
    outStr += "    return " + mdName + "(req, reply, option);\n";
    outStr += "}\n";
    outStr += "\n";
    outStr += "int32_t " + sdName + "::Stub::" + mdName + "(" + inputMsgName + " *req, " + outputMsgName +
        " **reply, const MessageOption &option)\n";
    outStr += "{\n";
    outStr += "    if (req == nullptr || reply == nullptr) {\n";
    outStr += "        return URPC_RETURN_ERROR;\n";
    outStr += "    }\n";
    outStr += "    FlowbufSgl requestSgl = req->serialize();\n";
    outStr += "    UrpcSgl requestUrpcSgl = ToUrpcSgl(requestSgl);\n";
    outStr += "    UrpcSgl replyUrpcSgl = {};\n";
    outStr += "    int32_t ret = SyncRawCall(\"" + mdName + "\", requestUrpcSgl, replyUrpcSgl, option);\n";
    outStr += "    if (ret != URPC_RETURN_SUCCESS) {\n";
    outStr += "        return ret;\n";
    outStr += "    }\n";
    outStr += "\n";
    outStr += "    FlowbufSgl replySgl = ToFlowbufSgl(replyUrpcSgl);\n";
    outStr += "    " + outputMsgName + " *fbReply = " + outputMsgName + "::deserialize(&replySgl);\n";
    outStr += "    if (fbReply == nullptr) {\n";
    outStr += "        free((void *)replyUrpcSgl.sge[0].addr);\n";
    outStr += "        return URPC_RETURN_ERROR;\n";
    outStr += "    }\n";
    outStr += "    *reply = fbReply;\n";
    outStr += "    return URPC_RETURN_SUCCESS;\n";
    outStr += "}\n";
    outStr += "\n";

    return outStr;
}

static string GetStubReponseRawStub(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    return GetStubRequestRawStub(sd, md);
}

static string GetStubBidirectionalRawStub(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    return GetStubRequestRawStub(sd, md);
}

static string GetStubRequestRawResumeStub(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    string outStr;
    string sdName = sd->get_name();
    string mdName = md->get_name();
    string inputMsgName = CppCommon::get_service_request_type(md);
    string outputMsgName = CppCommon::get_service_reply_type(md);

    outStr += "int32_t " + sdName + "::Stub::" + mdName + "(" + inputMsgName + " *req, " + outputMsgName +
        " **reply, int32_t requestId)\n";
    outStr += "{\n";
    outStr += "    if (req == nullptr || reply == nullptr) {\n";
    outStr += "        return URPC_RETURN_ERROR;\n";
    outStr += "    }\n";
    outStr += "    FlowbufSgl requestSgl = req->serialize();\n";
    outStr += "    UrpcSgl requestUrpcSgl = ToUrpcSgl(requestSgl);\n";
    outStr += "    UrpcSgl replyUrpcSgl = {};\n";
    outStr += "    int32_t ret = SyncRawCall(\"" + mdName + "\", requestUrpcSgl, replyUrpcSgl, requestId);\n";
    outStr += "    if (ret != URPC_RETURN_SUCCESS) {\n";
    outStr += "        return ret;\n";
    outStr += "    }\n";
    outStr += "\n";
    outStr += "    FlowbufSgl replySgl = ToFlowbufSgl(replyUrpcSgl);\n";
    outStr += "    " + outputMsgName + " *fbReply = " + outputMsgName + "::deserialize(&replySgl);\n";
    outStr += "    if (fbReply == nullptr) {\n";
    outStr += "        free((void *)replyUrpcSgl.sge[0].addr);\n";
    outStr += "        return URPC_RETURN_ERROR;\n";
    outStr += "    }\n";
    outStr += "    *reply = fbReply;\n";
    outStr += "    return URPC_RETURN_SUCCESS;\n";
    outStr += "}\n";
    outStr += "\n";

    return outStr;
}

static string GetStubReponseRawResumeStub(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    return GetStubRequestRawResumeStub(sd, md);
}

static string GetStubBidirectionalRawResumeStub(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    return GetStubRequestRawResumeStub(sd, md);
}

static string GetStubRequestRawCallbackStub(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    string outStr;
    string sdName = sd->get_name();
    string mdName = md->get_name();
    string inputMsgName = CppCommon::get_service_request_type(md);

    outStr += "int32_t " + sdName + "::Stub::Callback" + mdName + "(" + inputMsgName + " *req, " + mdName +
        "CallbackType func, void *userCtx)\n";
    outStr += "{\n";
    outStr += "    MessageOption option;\n";
    outStr += "    return Callback" + mdName + "(req, func, userCtx, option);\n";
    outStr += "}\n";
    outStr += "\n";
    outStr += "int32_t " + sdName + "::Stub::Callback" + mdName + "(" + inputMsgName + " *req,\n";
    outStr += "    " + mdName + "CallbackType func, void *userCtx, const MessageOption &option)\n";
    outStr += "{\n";
    outStr += "    if (req == nullptr || func == nullptr) {\n";
    outStr += "        return URPC_RETURN_ERROR;\n";
    outStr += "    }\n";
    outStr += "    FlowbufSgl requestSgl = req->serialize();\n";
    outStr += "    UrpcSgl requestUrpcSgl = ToUrpcSgl(requestSgl);\n";
    outStr += "    RequestCtx ctx = {.func = (void *)func, .userCtx = userCtx};\n";
    outStr += "    return CallbackRawCall(\"" + mdName +"\", requestUrpcSgl, " + mdName +
        "CallbackByBuffer, ctx, option);\n";
    outStr += "}\n";
    outStr += "\n";

    return outStr;
}

static string GetStubRequestRawCallbackStubCallback(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    string outStr;
    string sdName = sd->get_name();
    string mdName = md->get_name();
    string outputMsgName = CppCommon::get_service_reply_type(md);
    outStr += "int32_t " + sdName + "::Stub::" + mdName +
        "CallbackByBuffer(const uint8_t *buffer, uint32_t len, void *arg, int32_t requestId, int32_t status)\n";
    outStr += "{\n";
    outStr += "    int32_t ret;\n";
    outStr += "    if (arg == nullptr) {\n";
    outStr += "        return -1;\n";
    outStr += "    }\n";
    outStr += "    " + sdName + "::Stub *stubObj = dynamic_cast<" + sdName + "::Stub *>((Urpc::Stub *)arg);\n";
    outStr += "    FlowbufSgl replySgl = {{{.addr = (uint64_t)buffer, .length = (uint32_t)len}}, 1};\n";
    outStr += "    " + outputMsgName + " *fbReply = " + outputMsgName +
        "::deserialize(&replySgl);\n";
    outStr += "    RequestCtx ctx = stubObj->GetCtxByRequestId(requestId);\n";
    outStr += "    if (ctx.func == nullptr) {\n";
    outStr += "        return 0;\n";
    outStr += "    }\n";
    outStr += "    " + mdName + "CallbackType func = (" + mdName + "CallbackType)ctx.func;\n";
    outStr += "    UrpcCtx urpcCtx = {.requestId = requestId, .userCtx = ctx.userCtx};\n";
    outStr += "    if (fbReply == nullptr && status == URPC_RETURN_SUCCESS) {\n";
    outStr += "        ret = func(fbReply, urpcCtx, URPC_RETURN_ERROR);\n";
    outStr += "    } else {\n";
    outStr += "        ret = func(fbReply, urpcCtx, status);\n";
    outStr += "    }\n";
    outStr += "    if (ret != 0) {\n";
    outStr += "        return ret;\n";
    outStr += "    }\n";
    outStr += "    return 0;\n";
    outStr += "}\n";
    outStr += "\n";

    return outStr;
}

static string GetStubReponseRawCallbackStub(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    return GetStubRequestRawCallbackStub(sd, md);
}

static string GetStubReponseRawCallbackStubCallback(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    return GetStubRequestRawCallbackStubCallback(sd, md);
}

static string GetStubBidirectionalRawCallbackStub(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    return GetStubRequestRawCallbackStub(sd, md);
}

static string GetStubBidirectionalRawCallbackStubCallback(const shared_ptr<ServiceDesc> sd,
    const shared_ptr<MethodDesc> md)
{
    return GetStubRequestRawCallbackStubCallback(sd, md);
}

static string GetStubRequestRawCallbackResumeStub(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    string outStr;
    string sdName = sd->get_name();
    string mdName = md->get_name();
    string inputMsgName = CppCommon::get_service_request_type(md);

    outStr += "int32_t " + sdName + "::Stub::Callback" + mdName + "(" + inputMsgName + " *req,\n";
    outStr += "    " + mdName + "CallbackType func, void *userCtx, int32_t requestId)\n";
    outStr += "{\n";
    outStr += "    if (req == nullptr || func == nullptr) {\n";
    outStr += "        return URPC_RETURN_ERROR;\n";
    outStr += "    }\n";
    outStr += "    FlowbufSgl requestSgl = req->serialize();\n";
    outStr += "    UrpcSgl requestUrpcSgl = ToUrpcSgl(requestSgl);\n";
    outStr += "    RequestCtx ctx = {.func = (void *)func, .userCtx = userCtx};\n";
    outStr += "    return CallbackRawCall(\"" + mdName +"\", requestUrpcSgl, " + mdName +
        "CallbackByBuffer, ctx, requestId);\n";
    outStr += "}\n";
    outStr += "\n";

    return outStr;
}

static string GetStubReponseRawCallbackResumeStub(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    return GetStubRequestRawCallbackResumeStub(sd, md);
}

static string GetStubBidirectionalRawCallbackResumeStub(const shared_ptr<ServiceDesc> sd,
    const shared_ptr<MethodDesc> md)
{
    return GetStubRequestRawCallbackResumeStub(sd, md);
}

void CppUrpcLProcessor::generate_stub_method_cpp(const shared_ptr<ServiceDesc> sd)
{
    // insert stub functions
    for (uint32_t i = 0; i < sd->method_count(); i++) {
        shared_ptr<MethodDesc> md = sd->lookup_method(i);
        METHOD_TYPE type = CheckMethodType(md);
        if (type == METHOD_TYPE::DEFAULT) {
            m_impl_code_str += GetStubSyncStub(sd, md);
            m_impl_code_str += GetStubAsyncStub(sd, md);
            m_impl_code_str += GetStubCallbackStub(sd, md);
            m_impl_code_str += GetStubCallbackStubCallback(sd, md);
        } else if (type == METHOD_TYPE::REQUEST_STREAM) {
            m_impl_code_str += GetStubRequestStreamStub(sd, md);
        } else if (type == METHOD_TYPE::RESPONSE_STREAM) {
            m_impl_code_str += GetStubResponseStreamStub(sd, md);
        } else if (type == METHOD_TYPE::BIDIRECTIONAL_STREAM) {
            m_impl_code_str += GetStubBidirectionalStreamStub(sd, md);
        } else if (type == METHOD_TYPE::REQUEST_RAW) {
            m_impl_code_str += GetStubRequestRawStub(sd, md);
            m_impl_code_str += GetStubRequestRawResumeStub(sd, md);
            m_impl_code_str += GetStubRequestRawCallbackStub(sd, md);
            m_impl_code_str += GetStubRequestRawCallbackResumeStub(sd, md);
            m_impl_code_str += GetStubRequestRawCallbackStubCallback(sd, md);
        } else if (type == METHOD_TYPE::RESPONSE_RAW) {
            m_impl_code_str += GetStubReponseRawStub(sd, md);
            m_impl_code_str += GetStubReponseRawResumeStub(sd, md);
            m_impl_code_str += GetStubReponseRawCallbackStub(sd, md);
            m_impl_code_str += GetStubReponseRawCallbackResumeStub(sd, md);
            m_impl_code_str += GetStubReponseRawCallbackStubCallback(sd, md);
        } else if (type == METHOD_TYPE::BIDIRECTIONAL_RAW) {
            m_impl_code_str += GetStubBidirectionalRawStub(sd, md);
            m_impl_code_str += GetStubBidirectionalRawResumeStub(sd, md);
            m_impl_code_str += GetStubBidirectionalRawCallbackStub(sd, md);
            m_impl_code_str += GetStubBidirectionalRawCallbackResumeStub(sd, md);
            m_impl_code_str += GetStubBidirectionalRawCallbackStubCallback(sd, md);
        }
    }
}

static string GetServiceSnippetByMethodCpp(const std::shared_ptr<MethodDesc> &md)
{
    string outStr;
    string mdName = md->get_name();
    METHOD_TYPE type = CheckMethodType(md);
    if (type != METHOD_TYPE::RESPONSE_RAW && type != METHOD_TYPE::BIDIRECTIONAL_RAW) {
        outStr += "    ServiceMethod method" + mdName + " = {.funcName = \"" + mdName +
            "\", .arg = this, .func = " + mdName + "ByBuffer};\n";
        outStr += "    AddMethod(method" + mdName + ");\n";
    }

    return outStr;
}

void CppUrpcLProcessor::generate_service_constructor_cpp(const shared_ptr<ServiceDesc> sd)
{
    string sdName = sd->get_name();

    m_impl_code_str += "" + sdName + "::Service::Service()\n";
    m_impl_code_str += "{\n";
    // insert service registration
    for (uint32_t i = 0; i < sd->method_count(); i++) {
        shared_ptr<MethodDesc> md = sd->lookup_method(i);
        m_impl_code_str += GetServiceSnippetByMethodCpp(md);
    }
    m_impl_code_str += "}\n";
    m_impl_code_str += "\n";
}

static string GetDefaultServiceMethodCpp(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    string outStr;
    string sdName = sd->get_name();
    string mdName = md->get_name();
    string inputMsgName = CppCommon::get_service_request_type(md);
    string outputMsgName = CppCommon::get_service_reply_type(md);
    outStr += "void " + sdName + "::Service::" + mdName +
            "ByBuffer(const UrpcInParam *inParam, UrpcOutParam *outParam, void *arg)\n";
    outStr += "{\n";
    outStr += "    " + sdName + "::Service *serviceObj = (" + sdName + "::Service *)arg;\n";
    outStr += "    Flowbuffer *flowbuffer = new Flowbuffer();\n";
    outStr += "    " + outputMsgName + " *fbReply = " + outputMsgName + "::create(flowbuffer);\n";
    outStr += "    FlowbufSgl requestSgl = {{{.addr = (uint64_t)inParam->buffer, .length = inParam->length}}, 1};\n";
    outStr += "    " + inputMsgName + " *fbRequest = " + inputMsgName +
        "::deserialize(&requestSgl);\n";
    outStr += "\n";
    outStr += "    serviceObj->" + mdName + "(*fbRequest, *fbReply, flowbuffer);\n";
    outStr += "    FlowbufSgl replySgl = fbReply->serialize();\n";
    outStr += "    outParam->buffer = (uint8_t *)replySgl.sge[0].addr;\n";
    outStr += "    outParam->length = replySgl.sge[0].length;\n";
    outStr += "    delete flowbuffer;\n";
    outStr += "}\n";
    outStr += "\n";

    return outStr;
}

static string GetRequestStreamServiceMethodCpp(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    string outStr;
    string sdName = sd->get_name();
    string mdName = md->get_name();
    string inputMsgName = CppCommon::get_service_request_type(md);
    string outputMsgName = CppCommon::get_service_reply_type(md);
    outStr += "void " + sdName + "::Service::" + mdName +
            "ByBuffer(const UrpcInParam *inParam, UrpcOutParam *outParam, void *arg)\n";
    outStr += "{\n";
    outStr += "    " + sdName + "::Service *serviceObj = (" + sdName + "::Service *)arg;\n";
    outStr += "    ServerStream *stream = new ServerStream";
    outStr += "(inParam->serviceId, inParam->requestId, inParam->streamId, URPC_DATA_TYPE_STREAM);\n";
    outStr += "    ServerStreamReader<" + inputMsgName + "> *reader = new ServerStreamReader<" + inputMsgName +
        ">(stream);\n";
    outStr += "    Flowbuffer *flowbuffer = new Flowbuffer();\n";
    outStr += "    " + outputMsgName + " *fbReply = " + outputMsgName + "::create(flowbuffer);\n";
    outStr += "    serviceObj->" + mdName + "(reader, *fbReply, flowbuffer);\n";
    outStr += "    FlowbufSgl replySgl = fbReply->serialize();\n";
    outStr += "    outParam->buffer = (uint8_t *)replySgl.sge[0].addr;\n";
    outStr += "    outParam->length = replySgl.sge[0].length;\n";
    outStr += "    delete flowbuffer;\n";
    outStr += "    delete reader;\n";
    outStr += "}\n";
    outStr += "\n";

    return outStr;
}

static string GetResponseStreamServiceMethodCpp(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    string outStr;
    string sdName = sd->get_name();
    string mdName = md->get_name();
    string inputMsgName = CppCommon::get_service_request_type(md);
    string outputMsgName = CppCommon::get_service_reply_type(md);
    outStr += "void " + sdName + "::Service::" + mdName +
            "ByBuffer(const UrpcInParam *inParam, UrpcOutParam *outParam, void *arg)\n";
    outStr += "{\n";
    outStr += "    " + sdName + "::Service *serviceObj = (" + sdName + "::Service *)arg;\n";
    outStr += "    FlowbufSgl requestSgl = {{{.addr = (uint64_t)inParam->buffer, .length = inParam->length}}, 1};\n";
    outStr += "    " + inputMsgName + " *fbRequest = " + inputMsgName +
        "::deserialize(&requestSgl);\n";
    outStr += "    ServerStream *stream = new ServerStream";
    outStr += "(inParam->serviceId, inParam->requestId, inParam->streamId, URPC_DATA_TYPE_STREAM);\n";
    outStr += "    ServerStreamWriter<" + outputMsgName + "> *writer = new ServerStreamWriter<" + outputMsgName +
        ">(stream);\n";
    outStr += "    serviceObj->" + mdName + "(*fbRequest, writer);\n";
    outStr += "    delete writer;\n";
    outStr += "}\n";
    outStr += "\n";

    return outStr;
}

static string GetBidirectionalStreamServiceMethodCpp(const shared_ptr<ServiceDesc> sd, const shared_ptr<MethodDesc> md)
{
    string outStr;
    string sdName = sd->get_name();
    string mdName = md->get_name();
    string inputMsgName = CppCommon::get_service_request_type(md);
    string outputMsgName = CppCommon::get_service_reply_type(md);
    outStr += "void " + sdName + "::Service::" + mdName +
            "ByBuffer(const UrpcInParam *inParam, UrpcOutParam *outParam, void *arg)\n";
    outStr += "{\n";
    outStr += "    " + sdName + "::Service *serviceObj = (" + sdName + "::Service *)arg;\n";
    outStr += "    ServerStream *stream = new ServerStream";
    outStr += "(inParam->serviceId, inParam->requestId, inParam->streamId, URPC_DATA_TYPE_STREAM);\n";
    outStr += "    ServerStreamReaderWriter<" + inputMsgName + ", " + outputMsgName + "> *rw =\n";
    outStr += "        new ServerStreamReaderWriter<" + inputMsgName + ", " + outputMsgName + ">(stream);\n";
    outStr += "    serviceObj->" + mdName + "(rw);\n";
    outStr += "    delete rw;\n";
    outStr += "}\n";
    outStr += "\n";

    return outStr;
}

void CppUrpcLProcessor::generate_service_method_cpp(const shared_ptr<ServiceDesc> sd)
{
    // insert registered service functions
    for (uint32_t i = 0; i < sd->method_count(); i++) {
        shared_ptr<MethodDesc> md = sd->lookup_method(i);
        METHOD_TYPE type = CheckMethodType(md);
        if (type == METHOD_TYPE::DEFAULT || type == METHOD_TYPE::REQUEST_RAW) {
            m_impl_code_str += GetDefaultServiceMethodCpp(sd, md);
        } else if (type == METHOD_TYPE::REQUEST_STREAM) {
            m_impl_code_str += GetRequestStreamServiceMethodCpp(sd, md);
        } else if (type == METHOD_TYPE::RESPONSE_STREAM) {
            m_impl_code_str += GetResponseStreamServiceMethodCpp(sd, md);
        } else if (type == METHOD_TYPE::BIDIRECTIONAL_STREAM) {
            m_impl_code_str += GetBidirectionalStreamServiceMethodCpp(sd, md);
        }
    }
}

static string GetToUrpcSglAndToFlowbufSgl()
{
    string outStr = R"(static UrpcSgl ToUrpcSgl(FlowbufSgl InSgl)
{
    UrpcSgl OutSgl = {};
    if (InSgl.sge_num < URPC_SGE_NUM) {
        OutSgl.sge_num = InSgl.sge_num;
    } else {
        OutSgl.sge_num = URPC_SGE_NUM;
    }
    for (uint32_t i = 0; i < OutSgl.sge_num; i++) {
        OutSgl.sge[i].addr = InSgl.sge[i].addr;
        OutSgl.sge[i].length = InSgl.sge[i].length;
        OutSgl.sge[i].flag = InSgl.sge[i].flag;
    }
    return OutSgl;
}

static FlowbufSgl ToFlowbufSgl(UrpcSgl InSgl)
{
    FlowbufSgl OutSgl = {};
    if (InSgl.sge_num < FLOWBUF_SGE_NUM) {
        OutSgl.sge_num = InSgl.sge_num;
    } else {
        OutSgl.sge_num = FLOWBUF_SGE_NUM;
    }
    for (uint32_t i = 0; i < OutSgl.sge_num; i++) {
        OutSgl.sge[i].addr = InSgl.sge[i].addr;
        OutSgl.sge[i].length = InSgl.sge[i].length;
        OutSgl.sge[i].flag = InSgl.sge[i].flag;
    }
    return OutSgl;
}

)";
    return outStr;
}

void CppUrpcLProcessor::generate_tool_func_cpp()
{
    m_impl_code_str += GetToUrpcSglAndToFlowbufSgl();
}

void CppUrpcLProcessor::generate_conditional_compilation_macros(int32_t index)
{
    string upname = m_file_name;
    (void)transform(upname.begin(), upname.end(), upname.begin(), ::toupper);
    if (index == FILE_BEGIN) {
        m_head_code_str += "#ifndef XAMPLE_CPP_" + upname + "_URPC_FB_H\n";
        m_head_code_str += "#define XAMPLE_CPP_" + upname + "_URPC_FB_H\n";
    } else if (index == FILE_END) {
        m_head_code_str += "#endif";
    }
}
void CppUrpcLProcessor::generate_includes(const shared_ptr<FileDesc> fd)
{
    std::string name = fd->get_name();
    // if file contains no message, no .fb.h files should be included
    if (fd->message_count() > 0) {
        m_head_code_str += "#include \"" + name + ".fb.h\"\n";
    }
    m_head_code_str += R"(#include <string>
#include <iterator>
#include "securec.h"
#include "stdint.h"
#include "urpc.h"

)";
    m_impl_code_str += CppCommon::get_fd_includes(*fd);
    m_impl_code_str += "#include \"" + name + ".urpc.fb.h\"\n";
    m_impl_code_str += R"(#include <cstdlib>
#include <vector>

)";
}

void CppUrpcLProcessor::generate_namespace(int32_t index)
{
    auto namespace_info = CppCommon::get_namespace_info(m_package);
    if (index == FILE_BEGIN) {
        m_head_code_str += namespace_info.namespace_begin + "\n";
        m_impl_code_str += namespace_info.namespace_begin + "\n";
        m_impl_code_str += "using namespace flowbuf;\n";
        m_impl_code_str += "using namespace Urpc;\n";
        m_impl_code_str += "using namespace UrpcTransform;\n";
    } else if (index == FILE_END) {
        m_head_code_str += namespace_info.namespace_end;
        m_impl_code_str += namespace_info.namespace_end;
    }
}

}
}