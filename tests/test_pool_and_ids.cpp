#include <cstdint>
#include <random>
#include <unordered_map>
#include "check.h"
#include "lob/id_map.h"
#include "lob/pool.h"


void poolReusesSlots() {
    Pool pool(4);
    Slot a = pool.take(), b = pool.take();
    CHECK(a == 0 && b == 1);
    pool.giveBack(a);
    CHECK(pool.take() == 0);
    CHECK(pool.take() == 2);
    CHECK(pool.take() == 3);
    CHECK(pool.take() == NONE);        
}


void idMapMatchesUnorderedMap() {
    IdMap mine(50);                    
    std::unordered_map<std::uint64_t, Slot> real;
    std::mt19937 rng(1);
    for (int n = 0; n < 200000; n++) {
        std::uint64_t id = 1 + rng() % 120;
        if (real.count(id)) {
            mine.erase(id);
            real.erase(id);
        } else if (real.size() < 50) {
            mine.insert(id, n);
            real[id] = n;
        }
        std::uint64_t look = 1 + rng() % 120;
        auto it = real.find(look);
        CHECK(mine.find(look) == (it == real.end() ? NONE : it->second));
    }
    mine.erase(999);                    
}

int main() {
    RUN(poolReusesSlots);
    RUN(idMapMatchesUnorderedMap);
    return testResult();
}
