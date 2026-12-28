#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <random>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include "lob/bytes.h"
#include "lob/messages.h"

struct Info { char side; int cents; int shares; };

struct Stock {
    std::string name;
    int number;
    int startCents;
    char hit = 'B';             // the side that trades are hitting right now
    // Sorted so that begin() is always the next order to trade:
    // the best price first, then the oldest, because ids only go up.
    std::map<std::pair<int, std::uint64_t>, int> bids, asks;    // {price, id} -> shares
    std::unordered_map<std::uint64_t, Info> orders;
    std::vector<std::uint64_t> ids;                             // for picking a random order

    std::map<std::pair<int, std::uint64_t>, int>& sideOf(char s) { return s == 'B' ? bids : asks; }
    static int key(char s, int cents) { return s == 'B' ? -cents : cents; }

    void add(std::uint64_t id, Info o) {
        sideOf(o.side)[{key(o.side, o.cents), id}] = o.shares;
        orders[id] = o;
        ids.push_back(id);
    }
    void take(std::uint64_t id, int shares) {
        Info& o = orders[id];
        o.shares -= shares;
        if (o.shares > 0) return;
        sideOf(o.side).erase({key(o.side, o.cents), id});
        orders.erase(id);
    }
};

std::mt19937 rng(42);                                           // same file every time
int roll(int n) { return static_cast<int>(rng() % static_cast<unsigned>(n)); }   // 0 to n-1

std::ofstream out;
std::uint64_t now = 34200000000000ull;                          // 9:30 in the morning

template <typename M>
void send(M& m, char type, int stock, std::size_t extra = 0) {
    now += 100 + static_cast<std::uint64_t>(roll(2000));
    m.h.type = type;
    writeNumber(m.h.stock, static_cast<std::uint64_t>(stock));
    writeNumber(m.h.time, now);
    Byte len[2];
    writeNumber(len, sizeof(M) + extra);
    out.write(reinterpret_cast<const char*>(len), 2);
    out.write(reinterpret_cast<const char*>(&m), sizeof(M));
    const char zeros[8] = {};
    out.write(zeros, static_cast<std::streamsize>(extra));
}

// Mostly close to the best price, sometimes far away. Never crosses the other side.
int pickPrice(const Stock& s, char side) {
    int away = 0;
    while (away < 200 && roll(10) != 0) away++;
    if (side == 'B') {
        int top = s.asks.empty() ? s.startCents : s.asks.begin()->first.first - 1;
        return top - away;
    }
    int low = s.bids.empty() ? s.startCents + 1 : -s.bids.begin()->first.first + 1;
    return low + away;
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <file to write> <number of messages>\n";
        return 1;
    }
    out.open(argv[1], std::ios::binary);
    if (!out) { std::cerr << "can't write " << argv[1] << "\n"; return 1; }
    long long total = std::stoll(argv[2]);

    std::vector<Stock> stocks(3);
    const char* names[] = {"AAPL    ", "MSFT    ", "TSLA    "};
    const int prices[] = {25000, 42000, 33000};
    for (int i = 0; i < 3; i++) {
        stocks[i].name = names[i];
        stocks[i].number = i + 1;
        stocks[i].startCents = prices[i];
        StockInfo m{};
        std::memcpy(m.name, names[i], 8);
        send(m, 'R', i + 1);
    }

    std::uint64_t nextId = 1;
    for (long long n = 3; n < total; n++) {
        Stock& s = stocks[roll(3)];

        // Pick what happens. A small book only grows, and a big one shrinks.
        int dice = roll(100);
        if (s.orders.size() < 100) dice = 0;
        else if (s.orders.size() > 400 && dice < 45) dice = 50;

        // For a cancel or replace, pick a random order that still exists.
        std::uint64_t id = 0;
        while (dice >= 45 && dice < 88 && id == 0) {
            std::size_t k = rng() % s.ids.size();
            if (s.orders.count(s.ids[k])) id = s.ids[k];
            else { s.ids[k] = s.ids.back(); s.ids.pop_back(); }  // gone already, forget it
        }

        if (dice < 45) {                                        // a new order
            char side = roll(2) ? 'B' : 'S';
            Info o{side, pickPrice(s, side), 100 * (1 + roll(10))};
            AddOrder m{};
            writeNumber(m.id, nextId);
            m.side = side;
            writeNumber(m.shares, static_cast<std::uint64_t>(o.shares));
            std::memcpy(m.name, s.name.data(), 8);
            writeNumber(m.price, static_cast<std::uint64_t>(o.cents) * 100);
            if (roll(10) == 0) send(m, 'F', s.number, 4);
            else               send(m, 'A', s.number);
            s.add(nextId++, o);
        } else if (dice < 73) {                                 // cancel all of it
            Delete m{};
            writeNumber(m.id, id);
            send(m, 'D', s.number);
            s.take(id, s.orders[id].shares);
        } else if (dice < 78 && s.orders[id].shares > 1) {      // cancel some of it
            int shares = 1 + roll(s.orders[id].shares - 1);
            Cancel m{};
            writeNumber(m.id, id);
            writeNumber(m.shares, static_cast<std::uint64_t>(shares));
            send(m, 'X', s.number);
            s.take(id, shares);
        } else if (dice < 88) {                                 // replace
            char side = s.orders[id].side;
            s.take(id, s.orders[id].shares);
            Info o{side, pickPrice(s, side), 100 * (1 + roll(10))};
            Replace m{};
            writeNumber(m.oldId, id);
            writeNumber(m.newId, nextId);
            writeNumber(m.shares, static_cast<std::uint64_t>(o.shares));
            writeNumber(m.price, static_cast<std::uint64_t>(o.cents) * 100);
            send(m, 'U', s.number);
            s.add(nextId++, o);
        } else {                                                // a trade with the first in the queue
            if (roll(50) == 0) s.hit = s.hit == 'B' ? 'S' : 'B';   // so prices drift both ways
            char side = s.hit;
            if (s.sideOf(side).empty()) side = side == 'B' ? 'S' : 'B';
            id = s.sideOf(side).begin()->first.second;
            int shares = s.orders[id].shares;                   // usually all of it
            if (roll(4) == 0) shares = 1 + roll(shares);
            Executed m{};
            writeNumber(m.id, id);
            writeNumber(m.shares, static_cast<std::uint64_t>(shares));
            if (roll(5) == 0) send(m, 'C', s.number, 5);
            else              send(m, 'E', s.number);
            s.take(id, shares);
        }
    }
    out.flush();
    if (!out) { std::cerr << "writing failed\n"; return 1; }
    std::cout << "Wrote " << total << " messages to " << argv[1] << "\n";
}
