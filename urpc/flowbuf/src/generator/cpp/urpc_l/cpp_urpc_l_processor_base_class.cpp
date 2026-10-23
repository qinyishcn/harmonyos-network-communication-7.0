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

#include <iostream>
#include <string>
#include "cpp_urpc_l_processor.h"

namespace flowbuf {
namespace urpc_l {
void CppUrpcLProcessor::generate_base_class()
{
    m_head_code_str += R"(class AsyncClientUnaryTag : public Urpc::AsyncClientTag {
public:
    AsyncClientUnaryTag(Urpc::Stub *stub) : AsyncClientTag(stub) {}
    template <typename T>
    int32_t Wait(T &reply)
    {
        Urpc::StubReply stubReply = {};
        if (Urpc::AsyncClientTag::Wait(stubReply) != 0) {
            return URPC_RETURN_ERROR;
        }
        typedef typename std::iterator_traits<T>::value_type msgType;
        flowbuf::FlowbufSgl replySgl;
        replySgl.sge[0].addr = (uint64_t)stubReply.buf;
        replySgl.sge[0].length = stubReply.len;
        replySgl.sge_num = 1;
        reply = msgType::deserialize(&replySgl);
        if (reply == nullptr && stubReply.status == URPC_RETURN_SUCCESS) {
            free((void *)stubReply.buf);
            return URPC_RETURN_ERROR;
        }
        return stubReply.status;
    }
};

template <class R>
class ClientStreamReader final : public Urpc::Reader<R> {
public:
    ClientStreamReader(Urpc::ClientStream *stream) : m_stream(stream) {}
    ClientStreamReader(const ClientStreamReader &) = delete;
    ClientStreamReader &operator=(const ClientStreamReader &) = delete;
    ~ClientStreamReader()
    {
        if (m_stream != nullptr) {
            delete m_stream;
        }
    }
    bool Read(R **msg)
    {
        uint8_t *buffer = nullptr;
        uint32_t dataLen = 0;
        if (m_stream->GetResponse(&buffer, &dataLen) != 0) {
            return false;
        }
        flowbuf::FlowbufSgl replySgl;
        replySgl.sge[0].addr = (uint64_t)buffer;
        replySgl.sge[0].length = (uint32_t)dataLen;
        replySgl.sge_num = 1;
        *msg = R::deserialize(&replySgl);
        if (*msg == nullptr) {
            free((void *)buffer);
        }
        return true;
    }
    int32_t Finish()
    {
        return 0;
    }
private:
    Urpc::ClientStream *m_stream = nullptr;
};

template <class W, class R>
class ClientStreamWriter final : public Urpc::Writer<W> {
public:
    ClientStreamWriter(R **reply, Urpc::ClientStream *stream) : m_reply(reply), m_stream(stream) {}
    ClientStreamWriter(const ClientStreamWriter &) = delete;
    ClientStreamWriter &operator=(const ClientStreamWriter &) = delete;
    ~ClientStreamWriter()
    {
        if (m_stream != nullptr) {
            delete m_stream;
        }
    }
    int32_t Write(W *msg)
    {
        flowbuf::FlowbufSgl msgSgl = msg->serialize();
        return m_stream->SendData((const uint8_t *)msgSgl.sge[0].addr, msgSgl.sge[0].length);
    }
    bool WriteDone()
    {
        if (m_stream->Stop() != 0) {
            return false;
        }
        return true;
    }
    int32_t Finish()
    {
        uint8_t *buffer = nullptr;
        uint32_t dataLen = 0;
        int32_t ret = m_stream->GetResponse(&buffer, &dataLen);
        if (ret != 0) {
            return ret;
        }
        flowbuf::FlowbufSgl replySgl;
        replySgl.sge[0].addr = (uint64_t)buffer;
        replySgl.sge[0].length = (uint32_t)dataLen;
        replySgl.sge_num = 1;
        *m_reply = R::deserialize(&replySgl);
        if (*m_reply == nullptr) {
            free((void *)buffer);
        }
        return 0;
    }

private:
    R **m_reply = nullptr;
    Urpc::ClientStream *m_stream = nullptr;
};

template <class W, class R>
class ClientStreamReaderWriter final : public Urpc::Writer<W>, public Urpc::Reader<R> {
public:
    ClientStreamReaderWriter(Urpc::ClientStream *stream) : m_stream(stream) {}
    ClientStreamReaderWriter(const ClientStreamReaderWriter &) = delete;
    ClientStreamReaderWriter &operator=(const ClientStreamReaderWriter &) = delete;
    ~ClientStreamReaderWriter()
    {
        if (m_stream != nullptr) {
            delete m_stream;
        }
    }
    bool Read(R **msg)
    {
        uint8_t *buffer = nullptr;
        uint32_t dataLen = 0;
        if (m_stream->GetResponse(&buffer, &dataLen) != 0) {
            return false;
        }
        flowbuf::FlowbufSgl replySgl;
        replySgl.sge[0].addr = (uint64_t)buffer;
        replySgl.sge[0].length = (uint32_t)dataLen;
        replySgl.sge_num = 1;
        *msg = R::deserialize(&replySgl);
        if (*msg == nullptr) {
            free((void *)buffer);
        }
        return true;
    }
    int32_t Write(W *msg)
    {
        flowbuf::FlowbufSgl msgSgl = msg->serialize();
        return m_stream->SendData((const uint8_t *)msgSgl.sge[0].addr, msgSgl.sge[0].length);
    }
    bool WriteDone()
    {
        if (m_stream->Stop() != 0) {
            return false;
        }
        return true;
    }
    int32_t Finish()
    {
        return 0;
    }

private:
    Urpc::ClientStream *m_stream = nullptr;
};

template <class R>
class ServerStreamReader final : public Urpc::Reader<R> {
public:
    ServerStreamReader(Urpc::ServerStream *stream) : m_stream(stream) {}
    ServerStreamReader(const ServerStreamReader &) = delete;
    ServerStreamReader &operator=(const ServerStreamReader &) = delete;
    ~ServerStreamReader()
    {
        if (m_stream != nullptr) {
            delete m_stream;
        }
    }
    bool Read(R **msg)
    {
        uint8_t *buffer = nullptr;
        uint32_t dataLen = 0;
        int32_t ret = m_stream->GetRequest(&buffer, &dataLen);
        if (ret != 0) {
            return false;
        }
        flowbuf::FlowbufSgl replySgl;
        replySgl.sge[0].addr = (uint64_t)buffer;
        replySgl.sge[0].length = (uint32_t)dataLen;
        replySgl.sge_num = 1;
        *msg = R::deserialize(&replySgl);
        if (*msg == nullptr) {
            free((void *)buffer);
        }
        return true;
    }
private:
    Urpc::ServerStream *m_stream = nullptr;
};

template <class W>
class ServerStreamWriter final : public Urpc::Writer<W> {
public:
    ServerStreamWriter(Urpc::ServerStream *stream) : m_stream(stream) {}
    ServerStreamWriter(const ServerStreamWriter &) = delete;
    ServerStreamWriter &operator=(const ServerStreamWriter &) = delete;
    ~ServerStreamWriter()
    {
        if (m_stream != nullptr) {
            delete m_stream;
        }
    }
    int32_t Write(W *msg)
    {
        flowbuf::FlowbufSgl msgSgl = msg->serialize();
        return m_stream->SendData((const uint8_t *)msgSgl.sge[0].addr, msgSgl.sge[0].length);
    }
    bool WriteDone()
    {
        if (m_stream->Stop() != 0) {
            return false;
        }
        return true;
    }
private:
    Urpc::ServerStream *m_stream = nullptr;
};

template <class R, class W>
class ServerStreamReaderWriter final : public Urpc::Writer<W>, public Urpc::Reader<R> {
public:
    ServerStreamReaderWriter(Urpc::ServerStream *stream) : m_stream(stream) {}
    ServerStreamReaderWriter(const ServerStreamReaderWriter &) = delete;
    ServerStreamReaderWriter &operator=(const ServerStreamReaderWriter &) = delete;
    ~ServerStreamReaderWriter()
    {
        if (m_stream != nullptr) {
            delete m_stream;
        }
    }
    bool Read(R **msg)
    {
        uint8_t *buffer = nullptr;
        uint32_t dataLen = 0;
        int32_t ret = m_stream->GetRequest(&buffer, &dataLen);
        if (ret != 0) {
            return false;
        }
        flowbuf::FlowbufSgl replySgl;
        replySgl.sge[0].addr = (uint64_t)buffer;
        replySgl.sge[0].length = (uint32_t)dataLen;
        replySgl.sge_num = 1;
        *msg = R::deserialize(&replySgl);
        if (*msg == nullptr) {
            free((void *)buffer);
        }
        return true;
    }
    int32_t Write(W *msg)
    {
        flowbuf::FlowbufSgl msgSgl = msg->serialize();
        return m_stream->SendData((const uint8_t *)msgSgl.sge[0].addr, msgSgl.sge[0].length);
    }
    bool WriteDone()
    {
        if (m_stream->Stop() != 0) {
            return false;
        }
        return true;
    }
private:
    Urpc::ServerStream *m_stream = nullptr;
};

)";
}
}
}