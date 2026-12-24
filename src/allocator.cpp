#include "../arenix/include/region_alloc.h"
#include <sys/mman.h>
#include <new>
#include <unistd.h>


const size_t page_size = sysconf(_SC_PAGESIZE);

struct ra_region{
    char* base = nullptr;
    size_t capacity = 0;
    size_t max_capacity = 0;
    size_t offset = 0;
    size_t bytes_mapped = 0;
};

const size_t default_cap = size_t(1) << 10;   // 1 Kib = 1024 bytes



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

    r->bytes_mapped = cap % page_size == 0 ? cap : (cap / page_size + 1 ) * page_size; 

    return r;
}

void ra_destroy(ra_region_t* r){

    if(!r) return;

    munmap(r->base , r->bytes_mapped);
    delete(r);

    return;
}

void ra_warmup(ra_region_t* r){
    if(!r) return;

    volatile char* pt = r->base;
    while(pt < r->base + r->capacity){
        *pt = *pt;
        pt += page_size ;
    }

    return;
}
