#pragma once 
#include <cmath>
#include <cstdint>

using Price =  std::int64_t;


struct Order { 
    int id ; 
    char side ; 
    Price price; 
    int qty; 
}; 

struct Location {
    char side ; 
    Price price; 
}; 

inline Price toCents(double price){
    return std::llround(price * 100.0);
}


