#pragma once 
#include<cstdint>
#include<deque>
#include<map>
#include "types.h"

class OrderBook { 

    public : 

    Price bestAsk() const {return (ask.size() ? ask.begin()->first : -1) ; }
    Price bestBid() const {return (bid.size() ? bid.rbegin()->first : -1); }

    void add(int id, char side , double price , int qty){

        Order o{id,side,toCents(price),qty};


    }
    

    private : 

    using Level = std::deque<Order> ; 
    std::map<Price,Level> ask; 
    std::map<Price,Level> bid; 
    std::unordered_map<int,Location> where ; 
    




};