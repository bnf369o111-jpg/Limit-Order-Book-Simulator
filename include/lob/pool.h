#pragma once
#include <vector>
#include "lob/order.h"

class Pool {
public:
    explicit Pool(int size) : slots(size) {
        for (int i = 0; i < size; i++) slots[i].next = i + 1;   // chain the free slots
        slots[size - 1].next = NONE;
    }

    Slot take() {                       // instead of new
        Slot i = firstFree;
        if (i != NONE) firstFree = slots[i].next;
        return i;                       // NONE means the pool is full
    }

    void giveBack(Slot i) {             // instead of delete
        slots[i].next = firstFree;
        firstFree = i;
    }

    Order& operator[](Slot i) { return slots[i]; }
    const Order& operator[](Slot i) const { return slots[i]; }

private:
    std::vector<Order> slots;
    Slot firstFree = 0;
};