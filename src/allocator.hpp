#pragma once
#include <cstdint>
#include <unistd.h>


struct ra_region{
    char* base = nullptr;
    uint64_t capacity = 0;
    uint64_t max_capacity = 0;
    uint64_t bytes_reserved = 0;
    uint64_t bytes_used = 0;
    uint32_t flags = 0; 
};

const size_t page_size = sysconf(_SC_PAGESIZE);
const size_t default_cap = size_t(1) << 10;   // 1 Kib = 1024 bytes