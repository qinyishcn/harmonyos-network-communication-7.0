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

#include "flowbuffer.h"
#include <cstdint>
#include "securec.h"

namespace flowbuf {

// global allocator
static bool g_registered = false;
static Allocator g_allocator = {malloc, realloc, free};

Flowbuffer::Flowbuffer(size_t init_alloc_size)
    : m_alloc_head(nullptr),
    m_alloc_tail(nullptr),
    m_init_alloc_size(init_alloc_size),
    m_buffers_used_size(FLOWBUF_LAYOUT_HEADER_SIZE),
    m_buffer_addr(nullptr),
    m_ext_header_size(0) {}

Flowbuffer::Flowbuffer(size_t init_alloc_size, size_t ext_header_size)
    : m_alloc_head(nullptr),
    m_alloc_tail(nullptr),
    m_init_alloc_size(init_alloc_size),
    m_buffers_used_size(FLOWBUF_LAYOUT_HEADER_SIZE),
    m_buffer_addr(nullptr),
    m_ext_header_size(ext_header_size) {}

Flowbuffer::~Flowbuffer()
{
}

void* Flowbuffer::fb_alloc(size_t size)
{
    // first alloc
    uint64_t alloc_size = 0;
    if (m_alloc_head == nullptr) {
        if (size > m_init_alloc_size) {
            return nullptr;
        }

        alloc_size = m_init_alloc_size;
        if (alloc_size < FLOWBUF_LAYOUT_HEADER_SIZE + m_ext_header_size) {
            return nullptr;
        }
        if (!g_registered) {
            g_registered = true;
        }
        void *buffer = g_allocator.alloc(alloc_size);
        if (buffer == nullptr) {
            return nullptr;
        }
        if (memset_s(buffer, alloc_size, 0, alloc_size) != EOK) {
            return nullptr;
        }
        m_buffer_addr = (uint8_t *)buffer + m_ext_header_size;
        m_alloc_head = (uint8_t *)buffer + FLOWBUF_LAYOUT_HEADER_SIZE + m_ext_header_size;
        m_alloc_tail = (uint8_t *)buffer + alloc_size;
    } else if (static_cast<size_t>(m_alloc_tail - m_alloc_head) < size) { // rest size not enough
        // currently not supported
        return nullptr;
    }

    // used size
    m_buffers_used_size += static_cast<uint32_t>(size);
    *reinterpret_cast<uint32_t *>(m_buffer_addr) = m_buffers_used_size;
    uint8_t *rst_addr = m_alloc_head;
    m_alloc_head = m_alloc_head + size;
    return rst_addr;
}

void* Flowbuffer::fb_realloc(void *addr, size_t new_size) const
{
    // These codes are intented to avoid codecheck warning. Delete these useless codes when implements.
    (void)addr;
    (void)new_size;

    return nullptr;
}

void Flowbuffer::fb_free(void *addr) const
{
    // These codes are intented to avoid codecheck warning. Delete these useless codes when implements.

    (void)addr;
}

void Flowbuffer::release()
{
    if (g_allocator.free == nullptr) {
        return;
    }
    if (m_buffer_addr != nullptr) {
        g_allocator.free(m_buffer_addr - m_ext_header_size);
        m_buffer_addr = nullptr;
    }
    m_alloc_head = nullptr;
    m_alloc_tail = nullptr;
    m_buffers_used_size = FLOWBUF_LAYOUT_HEADER_SIZE;
}

handle Flowbuffer::create_string(const std::string &str)
{
    size_t str_size = str.size();
    if (str_size > UINT32_MAX - (OBJECT_OFFSET + 1)) {
        return 0;
    }

    uint8_t *str_addr = (uint8_t *)this->fb_alloc(str_size + OBJECT_OFFSET + 1);
    if (str_addr == nullptr) {
        return 0;
    }
    *reinterpret_cast<uint32_t *>(str_addr) = static_cast<uint32_t>(str_size) + 1;
    if (memcpy_s(reinterpret_cast<char*>(str_addr) + OBJECT_OFFSET, str_size + 1, str.c_str(), str_size) != EOK) {
        return 0;
    }
    return static_cast<handle>(str_addr - m_buffer_addr);
}

handle Flowbuffer::create_string(const char *str)
{
    if (str == nullptr) {
        return 0;
    }
    size_t str_size = strlen(str);
    if (str_size > UINT32_MAX - (OBJECT_OFFSET + 1)) {
        return 0;
    }

    uint8_t *str_addr = (uint8_t *)this->fb_alloc(str_size + OBJECT_OFFSET + 1);
    if (str_addr == nullptr) {
        return 0;
    }
    *reinterpret_cast<uint32_t *>(str_addr) = static_cast<uint32_t>(str_size) + 1;
    if (memcpy_s(reinterpret_cast<char*>(str_addr) + OBJECT_OFFSET, str_size + 1, str, str_size) != EOK) {
        return 0;
    }
    return static_cast<handle>(str_addr - m_buffer_addr);
}

handle Flowbuffer::create_bytes(uint8_t *content, uint32_t length)
{
    if (content == nullptr || length > (UINT32_MAX - OBJECT_OFFSET)) {
        return 0;
    }
    uint8_t *addr = (uint8_t *)this->fb_alloc(length + OBJECT_OFFSET);
    if (addr == nullptr) {
        return 0;
    }
    *reinterpret_cast<uint32_t *>(addr) = length;
    if (memcpy_s(addr + OBJECT_OFFSET, length, content, length) != EOK) {
        return 0;
    }
    return static_cast<handle>(addr - m_buffer_addr);
}

void Flowbuffer::free_obj(handle obj_offset) const
{
    uint8_t *addr = m_buffer_addr + obj_offset;
    if (static_cast<int32_t>(m_alloc_tail - addr) < 0) {
        return;
    }
    this->fb_free(addr);
}

handle Flowbuffer::calc_offset(uint8_t *addr) const
{
    if (addr == nullptr) {
        return 0;
    }
    return static_cast<handle>(addr - m_buffer_addr);
}

size_t Flowbuffer::get_free_size(void)  const
{
    return static_cast<size_t>(m_alloc_tail - m_alloc_head);
}

int8_t get_value_int8(const uint8_t *addr, const uint32_t length, const uint32_t offset)
{
    if (addr == nullptr || offset > length ||  length - offset < sizeof(int8_t)) {
        return 0;
    }

    return *static_cast<const int8_t *>(static_cast<const void*>(addr + offset));
}

uint32_t get_value_uint32(const uint8_t *addr, const uint32_t length, const uint32_t offset)
{
    if (addr == nullptr || offset > length || length - offset < sizeof(uint32_t)) {
        return 0;
    }

    return *static_cast<const uint32_t *>(static_cast<const void*>(addr + offset));
}

uint64_t get_value_uint64(const uint8_t *addr, const uint32_t length, const uint32_t offset)
{
    if (addr == nullptr || offset > length || length - offset < sizeof(uint64_t)) {
        return 0;
    }

    return *static_cast<const uint64_t *>(static_cast<const void*>(addr + offset));
}

const char* get_value_string(const uint8_t *addr, const uint32_t length, const uint32_t offset)
{
    if (addr == nullptr || offset > length || length - offset < sizeof(handle)) {
        return nullptr;
    }

    handle str_handle = *static_cast<const handle*>(static_cast<const void*>(addr + offset));
    if (str_handle == 0 || length < OBJECT_OFFSET || str_handle > (length - OBJECT_OFFSET)) {
        return nullptr;
    }

    uint32_t str_len = *static_cast<const uint32_t*>(static_cast<const void*>(addr + str_handle));
    if ((length - OBJECT_OFFSET) <= str_len || str_handle > ((length - OBJECT_OFFSET) - str_len)) {
        return nullptr;
    }

    return static_cast<const char*>(static_cast<const void*>(addr + str_handle + OBJECT_OFFSET));
}

bool serialize_rawdata(struct FlowbufSglDynamic &sgl, uint32_t index, RawData &raw_data_ptr, uint32_t &offset)
{
    if (index >= FLOWBUF_SGE_NUM || raw_data_ptr.is_serialized == 1) {
        return false;
    }

    FlowbufSge& sge = sgl.sge[index];
    sge.addr = static_cast<uint64_t>(raw_data_ptr.ptr);
    sge.flag = raw_data_ptr.flag;
    raw_data_ptr.offset = offset;

    if (raw_data_ptr.is_fd == 1) {
        if (raw_data_ptr.size > UINT32_MAX - offset) {
            return false;
        }
        sge.fd = raw_data_ptr.fd;
        raw_data_ptr.fd = 0;
        offset += raw_data_ptr.size;
    } else {
        if (raw_data_ptr.len > UINT32_MAX - offset) {
            return false;
        }
        sge.length = static_cast<uint32_t>(raw_data_ptr.len);
        offset += sge.length;
    }

    raw_data_ptr.is_serialized = 1;

    return true;
}

bool deserialize_single_raw(FlowbufSglDynamic const& sgl, uint32_t& index, RawData& rawdata, uint64_t& used_sge_size)
{
    if (rawdata.len == 0) {
        return true;
    }

    uint64_t length = rawdata.len;
    if (rawdata.is_fd == 1) {
        length = rawdata.size;
    }

    if (used_sge_size == sgl.sge[index].length) {
        ++index;
        used_sge_size = 0;
        if (index >= sgl.sge_num) {
            return false;
        }
    }

    if (length > UINT64_MAX - used_sge_size || used_sge_size + length > sgl.sge[index].length) {
        return false;
    }

    rawdata.ptr = sgl.sge[index].addr + used_sge_size;
    rawdata.is_serialized = 0;
    used_sge_size += length;
    return true;
}

void release_raw(Raw const& raw_data, uint64_t& freed_addr)
{
    if (raw_data.ptr == 0 || raw_data.len == 0) {
        return;
    } else if (freed_addr == raw_data.ptr) {
        freed_addr += raw_data.len;
    } else {
        g_allocator.free(reinterpret_cast<void*>(raw_data.ptr));
        freed_addr = raw_data.ptr + raw_data.len;
    }
}

bool register_flowbuf_allocator(Allocator const& allocator)
{
    if (g_registered || !allocator.alloc || !allocator.realloc || !allocator.free) {
        return false;
    }

    g_registered = true;
    g_allocator.alloc = allocator.alloc;
    g_allocator.realloc = allocator.realloc;
    g_allocator.free = allocator.free;
    return true;
}

Allocator get_flowbuf_allocator()
{
    return g_allocator;
}

void flowbuf_convert_sgl(const FlowbufSglDynamic &src, FlowbufSgl &dst)
{
    uint32_t n = src.sge_num;
    for (uint32_t i = 0; i < n; i++) {
        dst.sge[i] = src.sge[i];
    }
    dst.sge_num = n;
}

void flowbuf_convert_sgl(const FlowbufSgl &src, FlowbufSglDynamic &dst)
{
    uint32_t n = src.sge_num;
    for (uint32_t i = 0; i < n; i++) {
        dst.sge[i] = src.sge[i];
    }
    dst.sge_num = n;
}
}
