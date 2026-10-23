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

#ifndef CPP_SINGLE_BUFFER_H
#define CPP_SINGLE_BUFFER_H

#include <vector>
#include <utility>
#include <cstdint>
#include <string>
#include <cstring>
#include <iostream>

namespace flowbuf {

constexpr uint32_t EXPANSION_COEFFICIENT = 2;
constexpr uint32_t FLOWBUF_LAYOUT_HEADER_SIZE = 8;
constexpr uint32_t OBJECT_OFFSET = 4;
constexpr uint32_t STRING_PADDING = OBJECT_OFFSET + 1;
constexpr uint32_t FLOWBUF_SGE_NUM = 32;
constexpr size_t INIT_ALLOC_SIZE = (1UL << 20) - FLOWBUF_LAYOUT_HEADER_SIZE;
using handle = uint32_t;

using FlowbufOperator = int32_t (*)(uint8_t* dstBuf, uint32_t offset, uint32_t len, int32_t fd);

struct RawData {
    union {
        uint64_t ptr;
        int64_t offset;
        FlowbufOperator flowbufoperator;
    };

    union {
        uint64_t len;
        struct {
            uint32_t size;
            int32_t fd;
        };
    };

    union {
        uint8_t flag;
        struct {
            uint8_t is_serialized : 1;
            uint8_t is_reserved : 1;
            uint8_t is_rendezvoused : 1;
            uint8_t is_stream : 1;
            uint8_t reserved : 3;
            uint8_t is_fd : 1;
        };
    };
} __attribute__((packed));

class Raw {
public:
    Raw() : ptr(0), len(0), flag(0) {}
    Raw(uint64_t _ptr, uint64_t _len) : ptr(_ptr), len(_len), flag(0) {}
    Raw(FlowbufOperator _ptr, int32_t _fd, uint32_t _size) : flowbufoperator(_ptr), size(_size), fd(_fd), flag(0)
    {
        is_fd = 1;
    }
    ~Raw() {}

    inline Raw& set_reserve_flag()
    {
        is_reserved = 1;
        return *this;
    }

    inline Raw& clear_reserve_flag()
    {
        is_reserved = 0;
        return *this;
    }

    inline Raw& set_rendezvous_flag()
    {
        is_rendezvoused = 1;
        return *this;
    }

    inline Raw& clear_rendezvous_flag()
    {
        is_rendezvoused = 0;
        return *this;
    }

    inline Raw& set_stream_flag()
    {
        is_stream = 1;
        return *this;
    }

    inline Raw& clear_stream_flag()
    {
        is_stream = 0;
        return *this;
    }

    union {
        uint64_t ptr;
        int64_t offset;
        FlowbufOperator flowbufoperator;
    };

    union {
        uint64_t len;
        struct {
            uint32_t size;
            int32_t fd;
        };
    };

    union {
        uint8_t flag;
        struct {
            uint8_t reserved1 : 1;
            uint8_t is_reserved : 1;
            uint8_t is_rendezvoused : 1;
            uint8_t is_stream : 1;
            uint8_t reserved : 3;
            uint8_t is_fd : 1;
        };
    };
} __attribute__((packed));

struct Allocator {
    void *(*alloc)(size_t size);
    void *(*realloc)(void *addr, size_t size);
    void (*free)(void *addr);
};

struct FlowbufSge {
    union {
        uint64_t addr;
        FlowbufOperator flowbufoperator;
    };
    union {
        uint32_t length;
        int32_t fd;
    };
    uint32_t flag;
};

struct FlowbufSgl {
    struct FlowbufSge sge[FLOWBUF_SGE_NUM];
    uint32_t sge_num;
};

struct FlowbufSglDynamic {
    struct FlowbufSge *sge;
    uint32_t sge_num;
};

class Flowbuffer {
public:
    explicit Flowbuffer(size_t init_alloc_size = INIT_ALLOC_SIZE);
    Flowbuffer(size_t init_alloc_size, size_t ext_header_size);
    ~Flowbuffer();

    void *fb_alloc(size_t size);
    void *fb_realloc(void *addr, size_t new_size) const;
    void fb_free(void *addr) const;
    void release();

    handle create_string(const std::string &str);
    handle create_string(const char *str);
    handle create_bytes(uint8_t *content, uint32_t length);
    void free_obj(handle obj_offset) const;

    handle calc_offset(uint8_t *addr) const;
    size_t get_free_size(void) const;

private:
    uint8_t *m_alloc_head;
    uint8_t *m_alloc_tail;
    size_t m_init_alloc_size;
    uint32_t m_buffers_used_size;
    uint8_t *m_buffer_addr;
    size_t m_ext_header_size;
};

template <class T>
T* deserialize(uint8_t *addr, const uint32_t length)
{
    if (addr == nullptr || length <= FLOWBUF_LAYOUT_HEADER_SIZE) {
        return nullptr;
    }

    uint32_t buffer_size = *static_cast<uint32_t*>(static_cast<void*>(addr));
    uint32_t root_handle = *static_cast<uint32_t*>(static_cast<void*>(addr + OBJECT_OFFSET));
    if (length < buffer_size || root_handle < FLOWBUF_LAYOUT_HEADER_SIZE || buffer_size < FLOWBUF_LAYOUT_HEADER_SIZE ||
        root_handle > buffer_size - FLOWBUF_LAYOUT_HEADER_SIZE) {
        return nullptr;
    }

    uint8_t *obj_addr = addr + root_handle;
    uint32_t obj_size = *static_cast<uint32_t*>(static_cast<void*>(obj_addr));
    if (obj_size >= buffer_size || root_handle > buffer_size - obj_size ||
        *static_cast<uint32_t*>(static_cast<void*>(obj_addr + OBJECT_OFFSET)) != root_handle) {
        return nullptr;
    }

    return static_cast<T *>(static_cast<void*>(obj_addr));
}

int8_t get_value_int8(const uint8_t *addr, const uint32_t length, const uint32_t offset);
uint32_t get_value_uint32(const uint8_t *addr, const uint32_t length, const uint32_t offset);
uint64_t get_value_uint64(const uint8_t *addr, const uint32_t length, const uint32_t offset);
const char* get_value_string(const uint8_t *addr, const uint32_t length, const uint32_t offset);

bool serialize_rawdata(FlowbufSglDynamic &sgl, uint32_t index, RawData &raw_data_ptr, uint32_t &offset);

bool deserialize_single_raw(FlowbufSglDynamic const &sgl, uint32_t &index, RawData &rawdata, uint64_t &used_sge_size);

void release_raw(Raw const& raw_data, uint64_t& freed_addr);

bool register_flowbuf_allocator(Allocator const &allocator);
Allocator get_flowbuf_allocator();
void flowbuf_convert_sgl(const FlowbufSglDynamic &src, FlowbufSgl &dst);
void flowbuf_convert_sgl(const FlowbufSgl &src, FlowbufSglDynamic &dst);
}
#endif