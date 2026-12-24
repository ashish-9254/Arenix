#include "../arenix/include/region_alloc.h"
#include <sys/mman.h>



struct ra_region{
    char* base = nullptr;
    size_t capacity = 0;
    size_t max_capacity = 0;
    size_t offset = 0;
};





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


