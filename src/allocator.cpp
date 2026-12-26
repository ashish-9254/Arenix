#include "region_alloc.h"
#include <sys/mman.h>
#include <new>
#include "allocator.hpp"

// IDENTITY
const char* ra_name(void){
    return "ARENIX";
}

uint32_t ra_api_version(void){
    return RA_API_VERSION;
}

uint32_t ra_capabilities(void){
    return 0;
}



// LIFECYCLE
ra_region_t* ra_create(const ra_config_t* cfg){
    ra_config_t zero_cfg = {};

    if(!cfg){
        cfg = &zero_cfg;
    }

    if((cfg->max_capacity != 0) && (cfg->max_capacity < cfg->capacity)){
        return nullptr;
    }

    size_t cap = cfg->capacity;

    if(cap == 0){
        if((cfg->max_capacity != 0) && (cfg->max_capacity < default_cap)){
            cap = cfg->max_capacity;
        }
        else{
            cap = default_cap;
        }
    }

    ra_region* r = new(std::nothrow) ra_region();

    if(!r){
        return nullptr;
    }

    void* pt = mmap(nullptr , cap , PROT_READ | PROT_WRITE , MAP_PRIVATE | MAP_ANONYMOUS , -1 , 0);
    
    if(pt == MAP_FAILED){
        delete(r);
        return nullptr;
    }

    r->base = static_cast<char*> (pt);
    r->capacity = cap;
    r->max_capacity = cfg->max_capacity;
    r->flags = cfg->flags;

    r->bytes_reserved = cap % page_size == 0 ? cap : (cap / page_size + 1 ) * page_size; 

    return r;
}

void ra_destroy(ra_region_t* r){

    if(!r) return;

    munmap(r->base , r->bytes_reserved);
    delete(r);

    return;
}

void ra_warmup(ra_region_t* r){
    if(!r) return;

    if(! (r->flags & RA_CFG_PREFAULT)) return;

    volatile char* pt = r->base;
    while(pt < r->base + r->capacity){
        *pt = *pt;
        pt += page_size ;
    }

    return;
}


// Allocation

void* ra_alloc(ra_region_t* r, size_t size, size_t align){

    if((align % 2 != 0 && align > 1) || (align > 4096)){
        return nullptr;
    }

    if(align == 0) align = 1;

    uintptr_t padding = (align - (reinterpret_cast<uintptr_t>((r->base) + (r->bytes_used)) % align)) % align;

    if((padding > r->capacity - r->bytes_used) || (size > r->capacity - r->bytes_used - padding)){
        return nullptr;
    }

    if(SIZE_MAX - size - padding  > r->bytes_used){
        return nullptr;
    }

    char* p  = (r->base) + (r->bytes_used) + padding;
    r->bytes_used += size + padding;
 
    return (p);

}

void* ra_alloc_ex(ra_region_t* r, const ra_request_t* req){

}

void ra_free(ra_region_t* r, void* p, size_t size){

}
