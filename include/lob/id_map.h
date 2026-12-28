#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
#include "lob/order.h"

class IdMap {
public:
    // Makes room for at least twice maxItems, so there are always empty places.
    explicit IdMap(int maxItems) {
        std::size_t size = 2;
        bits = 1;
        while (size < 2 * static_cast<std::size_t>(maxItems)) { size *= 2; bits++; }
        table.resize(size);
        mask = size - 1;                // size is a power of two, so "& mask" means "% size"
    }

    Slot find(std::uint64_t id) const {
        std::size_t i = home(id);
        while (table[i].id != 0) {      // id 0 means "empty place"
            if (table[i].id == id) return table[i].slot;
            i = (i + 1) & mask;
        }
        return NONE;
    }

    // The caller checks first that the id is not 0 and not already here.
    void insert(std::uint64_t id, Slot slot) {
        std::size_t i = home(id);
        while (table[i].id != 0) i = (i + 1) & mask;
        table[i] = {id, slot};
    }

    // Just emptying the place would leave a hole, and a search would stop there too
    // early. So we walk on and move back every item that is allowed to fill the hole.
    void erase(std::uint64_t id) {
        std::size_t hole = home(id);
        while (table[hole].id != id) {
            if (table[hole].id == 0) return;      // not here
            hole = (hole + 1) & mask;
        }
        std::size_t i = hole;
        while (true) {
            i = (i + 1) & mask;
            if (table[i].id == 0) break;
            std::size_t walked = (i - home(table[i].id)) & mask;   // steps from its home
            std::size_t toHole = (i - hole) & mask;                // steps from the hole
            if (walked >= toHole) {               // moving back doesn't pass its home
                table[hole] = table[i];
                hole = i;
            }
        }
        table[hole] = {};
    }

private:
    struct Item { std::uint64_t id = 0; Slot slot = NONE; };

    // Multiply by a big odd number and keep the top bits: nearby ids get spread out.
    std::size_t home(std::uint64_t id) const {
        return (id * 0x9E3779B97F4A7C15ull) >> (64 - bits);
    }

    std::vector<Item> table;
    std::size_t mask = 0;
    int bits = 0;
};