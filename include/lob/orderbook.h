#pragma once 
#include<cstdint>
#include<deque>
#include<map>
#include "types.h"
#include<algorithm>
#include<unordered_map>

class OrderBook { 

    public : 

    Price bestAsk() const {return (ask.size() ? ask.begin()->first : -1) ; }
    Price bestBid() const {return (bid.size() ? bid.rbegin()->first : -1); }

    void add(int id, char side , double price , int qty){

        Order o{id,side,toCents(price),qty};

        if(o.qty <= 0){
            return ; 
        }

        match(o); 

        if(o.qty <= 0){
            return ; 
        }

        where[o.id] = {side,o.price};

        if(side == 'B'){
            bid[o.price].push_back(o);
        }else{
            ask[o.price].push_back(o);
        }

        return ; 

    }


    bool cancel(int id){

        auto found = where.find(id); 

        if(found == where.end())return false;

        auto location = found->second ; 
        auto side = location.side;
        auto price = location.price; 

        Level& level = (side == 'B' ? bid[price] : ask[price]); 

        for(auto it = level.begin() ; it != level.end() ; it++){
            if(it->id == id){
                level.erase(it);
                break;
            }
        }


        if(level.empty()){
            (side == 'B' ? bid.erase(bid.find(price)) : ask.erase(ask.find(price)));
        }

        where.erase(id);

        return true; 

    }
    

    private : 

    using Level = std::deque<Order> ; 
    std::map<Price,Level> ask; 
    std::map<Price,Level> bid; 
    std::unordered_map<int,Location> where ; 
    

    void match(Order& o){

        char side = o.side;

        if(side == 'B'){
            if(ask.empty()){
                return ; 
            }
        }

        if(side == 'S'){
            if(bid.empty()){
                return ; 
            }
        }


        while(o.qty > 0){

            if(side == 'B' && ask.empty()){
                return;
            }

            if(side == 'S' && bid.empty()){
                return;
            }

            auto it = (side == 'B') ? (ask.begin()) : (std::prev(bid.end())); 
            Level& level = it->second; 

            if(side == 'B' && (it->first > o.price))return ;
            if(side == 'S' && (it->first < o.price))return ;

            while(o.qty > 0 && level.size()){

                Order& o1 = level.front(); 
                int filled = std::min(o1.qty,o.qty); 
                o.qty -= filled; 
                o1.qty -= filled;

                if(o1.qty == 0){
                    where.erase(o1.id);
                    level.pop_front();
                }

            }

            if(level.size() == 0){
                ((side == 'B') ? ask.erase(it) : (bid.erase(it))) ;  
            }
            
        }

    }

};