#include "region_alloc.h"
#include <sys/mman.h>
#include <new>
#include "allocator.hpp"

const size_t page_size = sysconf(_SC_PAGESIZE);
const size_t default_cap = size_t(4) << 10;   // 4 Kib = 4 * 1024 bytes

// IDENTITY
const char* ra_name(void){
    return "ARENIX";
}

uint32_t ra_api_version(void){
    return RA_API_VERSION;
}

uint32_t ra_capabilities(void){
    return RA_CAP_PREFAULT;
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

    ra_chunk* c =  new(std::nothrow) ra_chunk();

    if(!c){
        delete(r);
        return nullptr;
    }

    void* pt = mmap(nullptr , cap , PROT_READ | PROT_WRITE , MAP_PRIVATE | MAP_ANONYMOUS , -1 , 0);
    
    if(pt == MAP_FAILED){
        delete(r);
        delete(c);
        return nullptr;
    }

    c->base = static_cast<char*> (pt);
    c->capacity = cap;

    r->start = c;
    r->current = c;
    r->capacity = cap;
    r->max_capacity = cfg->max_capacity;
    r->flags = cfg->flags;

    r->bytes_reserved = (cap % page_size == 0 ? cap : (cap / page_size + 1) * page_size) + sizeof(ra_region) + sizeof(ra_chunk);
    r->chunk_count = 1;

    return r;
}

void ra_destroy(ra_region_t* r){

    if(!r) return;

    // munmap(r->start->base , r->bytes_reserved);

    ra_chunk* i = r->start;
    ra_chunk* j = r->start;

    while(i){
        munmap(i->base , i->capacity);
        j = i;
        i = i->next;
        delete(j);
    }

    delete(r);

    return;
}

void ra_warmup(ra_region_t* r){
    if(!r) return;

    if(! (r->flags & RA_CFG_PREFAULT)) return;

    // volatile char* pt = r->start->base;
    // while(pt < r->start->base + r->capacity){
    //     *pt = *pt;
    //     pt += page_size ;
    // }

    ra_chunk* i = r->start;
    volatile char* pt = i->base;

    while(i){
        pt = i->base;
        while(pt < i->base + i->capacity){
            *pt = *pt;
            pt += page_size ;
        }
        i = i->next;
    }

    return;
}


// Allocation

void* ra_alloc(ra_region_t* r, size_t size, size_t align){

    if(!r) return nullptr;
    if(align == 0) align = 1;
    if(((align & (align - 1)) != 0) || (align > RA_MAX_ALIGN)){
        return nullptr;
    }

    if(size == 0) return r->start->base;

    uintptr_t cur_ptr = reinterpret_cast<uintptr_t>(r->current->base + r->current->offset);
    size_t padding = (-cur_ptr) & (align - 1);
    if((size > SIZE_MAX - padding) || (SIZE_MAX - size - padding  < r->bytes_used)){
        return nullptr;
    }

    size_t tail = r->current->capacity - r->current->offset ;

    if((padding > tail) || (size > tail - padding)){

        // while(r->current->next && (r->current->next->capacity) < size){
        //         ra_chunk* del = r->current->next;
        //         r->current->next = del->next;

        //         r->capacity -= del->capacity;
        //         r->bytes_reserved -= (sizeof(ra_chunk) + (del->capacity % page_size == 0 ? del->capacity : (del->capacity / page_size + 1) * page_size));
        //         r->chunk_count--;

        //         munmap(del->base , del->capacity);
        //         delete(del);
        // }

        // if(r->current->next){
        //     r->current = r->current->next;

        //     r->current->offset = size;
        //     r->bytes_requested += size;
        //     r->bytes_used += size + tail;
        //     r->peak_bytes_used = r->peak_bytes_used > r->bytes_used ? r->peak_bytes_used : r->bytes_used;
        //     r->slow_path_count++;

        //    return r->current->base;
        // }


        ra_chunk* p = r->current;
        ra_chunk* t = p->next;

        while(t && size > t->capacity){
            p = t;
            t = t->next;
        }

        if(t){
            if(p != r->current){
                p->next = t->next;
                t->next = r->current->next;
                r->current->next = t;
            }
            
            r->current = r->current->next;

            r->current->offset = size;
            r->bytes_requested += size;
            r->bytes_used += size + tail;
            r->peak_bytes_used = r->peak_bytes_used > r->bytes_used ? r->peak_bytes_used : r->bytes_used;
            r->slow_path_count++;

            return r->current->base;
        }
        
        while(r->current->next){
            ra_chunk* del = r->current->next;
            r->current->next = del->next;

            r->capacity -= del->capacity;
            r->bytes_reserved -= (sizeof(ra_chunk) + (del->capacity % page_size == 0 ? del->capacity : (del->capacity / page_size + 1) * page_size));
            r->chunk_count--;

            munmap(del->base , del->capacity);
            delete(del);
        }


        if(r->max_capacity != 0 && (size > r->max_capacity - r->capacity)){
            return nullptr;
        }
        else{
            // GROWTH

            size_t growth = 2 * r->current->capacity > size ? 2 * r->current->capacity : size;

            if(r->max_capacity != 0){
                if(growth > r->max_capacity - r->capacity){
                    growth = r->max_capacity - r->capacity;
                }
            }

            ra_chunk* c = new(std::nothrow) ra_chunk();
            if(!c){
                return nullptr;
            }
            void* pt  = mmap(nullptr , growth , PROT_READ | PROT_WRITE , MAP_PRIVATE | MAP_ANONYMOUS , -1 , 0);
            if(pt == MAP_FAILED){
                delete(c);
                return nullptr;
            }

            c->base = static_cast<char*>(pt);
            c->capacity = growth;

            r->chunk_count++;
            r->slow_path_count++;

            r->current->next = c;

            r->current = c;

            r->capacity += growth;

            char* p = c->base ;

            r->current->offset += size;
            r->bytes_requested += size;
            r->bytes_reserved += (growth % page_size == 0 ? growth : (growth / page_size + 1) * page_size) + sizeof(ra_chunk);
            r->bytes_used += size + tail;
            r->peak_bytes_used = r->peak_bytes_used > r->bytes_used ? r->peak_bytes_used : r->bytes_used;

            return p;
        }
    }

    char* p = r->current->base + r->current->offset + padding;

    r->current->offset += size + padding;
    r->bytes_requested += size;
    r->bytes_used += size + padding;
    r->peak_bytes_used = r->peak_bytes_used > r->bytes_used ? r->peak_bytes_used : r->bytes_used;
 
    return p;
}

void* ra_alloc_ex(ra_region_t* r, const ra_request_t* req){
    if(!r) return nullptr;
    if(!req) return nullptr;

    return ra_alloc(r , req->size , req->align);
}

void ra_free(ra_region_t* r, void* p, size_t size){;}

// BULK RELEASE

ra_marker_t ra_mark(ra_region_t* r){
    /* 
    0-> current chunk
    1-> bytes used
    2 > bytes_requested
    3=> current chunk offset
    */

    ra_marker_t mark = {};

    if(!r) return mark;

    mark.opaque[0] = reinterpret_cast<uintptr_t>(r->current);
    mark.opaque[1] = r->bytes_used;
    mark.opaque[2] = r->bytes_requested;
    mark.opaque[3] = r->current->offset;

    return mark;
}

void ra_rewind(ra_region_t* r, ra_marker_t m){
    if(!r) return;
    if(m.opaque[0] == 0) return;

    r->current = reinterpret_cast<ra_chunk*>(m.opaque[0]);
    r->bytes_used = m.opaque[1];
    r->bytes_requested = m.opaque[2];
    r->current->offset = m.opaque[3];

}

void ra_reset(ra_region_t* r){
    if(!r) return;

    r->bytes_requested = 0;
    r->bytes_used = 0; 
    r->current = r->start;
    r->start->offset = 0;
}

void ra_epoch_advance(ra_region_t* r){;}


// INTROSPECTION

void ra_get_stats(const ra_region_t* r, ra_stats_t* out){
    if(!r) return;
    if(!out) return;

    out->bytes_requested = r->bytes_requested;
    out->bytes_reserved = r->bytes_reserved;
    out->bytes_used = r->bytes_used;
    out->chunk_count = r->chunk_count;
    out->peak_bytes_used = r->peak_bytes_used;
    out->slow_path_count = r->slow_path_count;

    for (auto& x : out->reserved) x = 0;
}
