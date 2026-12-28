#pragma once
#include <cstdint>

using Slot = std::int32_t;      
constexpr Slot NONE = -1;       

struct alignas(32) Order {
    std::uint64_t id;           
    std::int32_t cents;         
    std::int32_t shares;        
    Slot prev;                  
    Slot next;                  
    char side;      

};

static_assert(sizeof(Order) == 32, "two orders must fit in one cache line");