// test_book.cpp - the order book, by hand and against a simple std::map book.
#include <cstdint>
#include <list>
#include <map>
#include <random>
#include <unordered_map>
#include <utility>
#include <vector>
#include "check.h"
#include "lob/book.h"

void emptyBook() {
    Book b(10);
    CHECK(b.bestBid() == NONE && b.bestAsk() == NONE);
    CHECK(!b.remove(1));
    CHECK(!b.reduce(1, 10));
    CHECK(!b.replace(1, 2, 100, 10));
    CHECK(b.sharesAt('B', 100) == 0);
    CHECK(b.firstInQueue('B', 100) == 0);
}

void bestPriceMoves() {
    Book b(10);
    b.add(1, 'B', 9998, 50);
    b.add(2, 'B', 10000, 30);
    b.add(3, 'B', 9997, 20);
    CHECK(b.bestBid() == 10000);
    b.remove(2);
    CHECK(b.bestBid() == 9998);         
    b.add(4, 'S', 10005, 10);
    b.add(5, 'S', 10002, 10);
    CHECK(b.bestAsk() == 10002);
    b.remove(5);
    CHECK(b.bestAsk() == 10005);
    b.remove(4);
    CHECK(b.bestAsk() == NONE);
}

void leaveFromAnywhere() {            
    Book b(10);
    b.add(4, 'B', 10000, 10);
    b.add(7, 'B', 10000, 20);
    b.add(2, 'B', 10000, 30);
    b.remove(7);                        // the middle
    CHECK(b.sharesAt('B', 10000) == 40);
    CHECK(b.firstInQueue('B', 10000) == 4);
    b.remove(4);                        // the head
    CHECK(b.firstInQueue('B', 10000) == 2);
    b.remove(2);                        // the last one
    CHECK(b.firstInQueue('B', 10000) == 0);
    CHECK(b.orderCount() == 0);
}

void reduceKeepsPlaceButReplaceLosesIt() {
    Book b(10);
    b.add(1, 'S', 10000, 100);
    b.add(2, 'S', 10000, 100);
    b.reduce(1, 40);
    CHECK(b.sharesAt('S', 10000) == 160);
    CHECK(b.firstInQueue('S', 10000) == 1);     // still first
    b.replace(1, 3, 10000, 60);
    CHECK(b.firstInQueue('S', 10000) == 2);     // 3 went to the back
    b.reduce(2, 100);                           // all of it: the order is gone
    CHECK(b.firstInQueue('S', 10000) == 3);
    CHECK(!b.remove(2));
}

void badOrdersAreRefused() {
    Book b(3);
    CHECK(b.add(1, 'B', 10000, 10));
    CHECK(!b.add(1, 'B', 10000, 10));                   // same id
    CHECK(!b.add(0, 'B', 10000, 10));                   // 0 means empty in the id map
    CHECK(!b.add(2, 'Z', 10000, 10));
    CHECK(!b.add(2, 'B', 10000, 0));
    CHECK(!b.add(2, 'B', 0, 10));
    CHECK(!b.add(2, 'B', 10000 + Book::WINDOW, 10));    // outside the price array
    CHECK(b.orderCount() == 1);
    CHECK(b.add(2, 'B', 10000 + Book::WINDOW / 2 - 1, 10));   // the last price inside
    CHECK(b.add(3, 'S', 1, 10));                        // the lowest price possible
    CHECK(!b.add(4, 'S', 2, 10));                       // the pool is full
    b.remove(3);
    CHECK(b.add(4, 'S', 2, 10));                        // room again
}

// The simple version: slow, but easy to trust.
struct SlowBook {
    struct One { std::uint64_t id; int shares; };
    std::map<int, std::list<One>> bids, asks;
    std::unordered_map<std::uint64_t, std::pair<char, int>> where;

    std::map<int, std::list<One>>& side(char s) { return s == 'B' ? bids : asks; }
    void add(std::uint64_t id, char s, int cents, int shares) {
        side(s)[cents].push_back({id, shares});
        where[id] = {s, cents};
    }
    void reduce(std::uint64_t id, int shares) {
        auto [s, cents] = where[id];
        auto& queue = side(s)[cents];
        for (auto it = queue.begin(); it != queue.end(); ++it) {
            if (it->id != id) continue;
            it->shares -= shares;
            if (it->shares <= 0) {
                queue.erase(it);
                where.erase(id);
                if (queue.empty()) side(s).erase(cents);
            }
            return;
        }
    }
    int bestBid() { return bids.empty() ? NONE : bids.rbegin()->first; }
    int bestAsk() { return asks.empty() ? NONE : asks.begin()->first; }
};

// Do 300,000 random things to both books. They must agree after every single one.
void matchesTheSlowBook() {
    Book fast(500);
    SlowBook slow;
    std::mt19937 rng(7);
    std::uint64_t nextId = 1;
    std::vector<std::uint64_t> ids;
    int before = failures;
    for (int n = 0; n < 300000 && failures == before; n++) {
        int cents = 10000 + static_cast<int>(rng() % 40) - 20;
        int shares = 1 + static_cast<int>(rng() % 100);
        char side = rng() % 2 ? 'B' : 'S';
        unsigned dice = rng() % 100;
        if (ids.empty() || (dice < 50 && ids.size() < 500)) {
            CHECK(fast.add(nextId, side, cents, shares));
            slow.add(nextId, side, cents, shares);
            ids.push_back(nextId++);
        } else {
            std::size_t k = rng() % ids.size();
            std::uint64_t id = ids[k];
            if (dice < 70) {
                CHECK(fast.remove(id));
                slow.reduce(id, 1000000);
            } else if (dice < 90) {
                CHECK(fast.reduce(id, shares));
                slow.reduce(id, shares);
            } else {
                side = slow.where[id].first;
                CHECK(fast.replace(id, nextId, cents, shares));
                slow.reduce(id, 1000000);
                slow.add(nextId, side, cents, shares);
                ids.push_back(nextId++);
            }
            if (!slow.where.count(id)) { ids[k] = ids.back(); ids.pop_back(); }
        }

        CHECK(fast.bestBid() == slow.bestBid());
        CHECK(fast.bestAsk() == slow.bestAsk());
        CHECK(fast.orderCount() == static_cast<int>(slow.where.size()));
        for (char s : {'B', 'S'}) {                     // one price, both sides
            long long sum = 0;
            auto level = slow.side(s).find(cents);
            bool any = level != slow.side(s).end();
            if (any) for (auto& o : level->second) sum += o.shares;
            CHECK(fast.sharesAt(s, cents) == sum);
            CHECK(fast.firstInQueue(s, cents) == (any ? level->second.front().id : 0));
        }
    }
}

int main() {
    RUN(emptyBook);
    RUN(bestPriceMoves);
    RUN(leaveFromAnywhere);
    RUN(reduceKeepsPlaceButReplaceLosesIt);
    RUN(badOrdersAreRefused);
    RUN(matchesTheSlowBook);
    return testResult();
}
