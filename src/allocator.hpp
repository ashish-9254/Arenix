#pragma once
#include <cstdint>
#include <unistd.h>

struct  ra_chunk{
    char* base = nullptr;
    uint64_t capacity = 0;
    ra_chunk* next = nullptr;
    ra_chunk* prev = nullptr;
    size_t offset = 0;
};

struct ra_region{
    ra_chunk* start = nullptr;
    ra_chunk* current = nullptr;
    uint64_t capacity = 0;
    uint64_t max_capacity = 0;
    uint64_t bytes_requested = 0;
    uint64_t bytes_used = 0;
    uint64_t bytes_reserved = 0;
    uint64_t peak_bytes_used = 0;
    uint64_t slow_path_count = 0;
    uint64_t chunk_count = 0;
    uint32_t flags = 0; 
};

const size_t page_size = sysconf(_SC_PAGESIZE);
const size_t default_cap = size_t(4) << 10;   // 4 Kib = 4 * 1024 bytes