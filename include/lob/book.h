#pragma once
#include <cstdint>
#include <vector>
#include "lob/id_map.h"
#include "lob/order.h"
#include "lob/pool.h"

struct Level {                  
    std::int64_t shares = 0;    
    Slot head = NONE;           
    Slot tail = NONE;           
};

class Book {
public:
    static constexpr int WINDOW = 1 << 16;    

    explicit Book(int maxOrders)
        : pool(maxOrders), ids(maxOrders), bids(WINDOW), asks(WINDOW) {}

    bool add(std::uint64_t id, char side, int cents, int shares) {
        if (id == 0 || shares <= 0) return false;
        if (side != 'B' && side != 'S') return false;
        if (minPrice == NOT_SET) minPrice = cents - WINDOW / 2;   // first order: centre on it
        if (!inWindow(cents)) return false;
        if (ids.find(id) != NONE) return false;

        Slot i = pool.take();
        if (i == NONE) return false;           // the pool is full
        Order& o = pool[i];
        o.id = id;
        o.side = side;
        o.cents = cents;
        o.shares = shares;
        ids.insert(id, i);
        pushBack(levelOf(o), i);

        if (side == 'B') {
            bidOrders++;
            if (topBid == NONE || cents > topBid) topBid = cents;
        } else {
            askOrders++;
            if (topAsk == NONE || cents < topAsk) topAsk = cents;
        }
        return true;
    }

    bool reduce(std::uint64_t id, int shares) {
        Slot i = ids.find(id);
        if (i == NONE || shares <= 0) return false;
        Order& o = pool[i];
        if (shares >= o.shares) {          
            removeSlot(i);
        } else {
            o.shares -= shares;
            levelOf(o).shares -= shares;
        }
        return true;
    }

    bool remove(std::uint64_t id) {
        Slot i = ids.find(id);
        if (i == NONE) return false;
        removeSlot(i);
        return true;
    }

    bool replace(std::uint64_t oldId, std::uint64_t newId, int cents, int shares) {
        Slot i = ids.find(oldId);
        if (i == NONE) return false;
        char side = pool[i].side;             
        removeSlot(i);
        return add(newId, side, cents, shares);
    }

    int bestBid() const { return topBid; }
    int bestAsk() const { return topAsk; }

    std::int64_t sharesAt(char side, int cents) const {
        if (minPrice == NOT_SET || !inWindow(cents)) return 0;
        return (side == 'B' ? bids : asks)[cents - minPrice].shares;
    }

    std::uint64_t firstInQueue(char side, int cents) const {
        if (minPrice == NOT_SET || !inWindow(cents)) return 0;
        Slot head = (side == 'B' ? bids : asks)[cents - minPrice].head;
        return head == NONE ? 0 : pool[head].id;
    }

    int orderCount() const { return bidOrders + askOrders; }

private:
    static constexpr int NOT_SET = -2000000000;

    bool inWindow(int cents) const {
        return cents > 0 && cents >= minPrice && cents - minPrice < WINDOW;
    }

    Level& levelOf(const Order& o) {
        return (o.side == 'B' ? bids : asks)[o.cents - minPrice];
    }

    void pushBack(Level& level, Slot i) {
        pool[i].prev = level.tail;
        pool[i].next = NONE;
        if (level.tail != NONE) pool[level.tail].next = i;
        else                    level.head = i;
        level.tail = i;
        level.shares += pool[i].shares;
    }

    void unlink(Level& level, Slot i) {
        Slot p = pool[i].prev;
        Slot n = pool[i].next;
        if (p != NONE) pool[p].next = n; else level.head = n;
        if (n != NONE) pool[n].prev = p; else level.tail = p;
        level.shares -= pool[i].shares;
    }

    void removeSlot(Slot i) {
        Order& o = pool[i];
        unlink(levelOf(o), i);
        ids.erase(o.id);
        if (o.side == 'B') { bidOrders--; fixBestBid(); }
        else               { askOrders--; fixBestAsk(); }
        pool.giveBack(i);                     
    }

    void fixBestBid() {
        if (bidOrders == 0) { topBid = NONE; return; }
        while (bids[topBid - minPrice].head == NONE) topBid--;
    }
    void fixBestAsk() {
        if (askOrders == 0) { topAsk = NONE; return; }
        while (asks[topAsk - minPrice].head == NONE) topAsk++;
    }

    Pool pool;
    IdMap ids;
    std::vector<Level> bids;                   
    std::vector<Level> asks;
    int minPrice = NOT_SET;
    int topBid = NONE;
    int topAsk = NONE;
    int bidOrders = 0;
    int askOrders = 0;
};
