// test_engine.cpp - raw messages in, book and signals out.
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>
#include "check.h"
#include "lob/engine.h"
#include "lob/replay.h"

// Count every "new" in this program, to prove that the replay does none.
static long long news = 0;
void* operator new(std::size_t n) {
    news++;
    if (void* p = std::malloc(n)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

// ---------- helpers that build a small file in memory ----------

template <typename M>
void put(std::string& file, M m, char type, int stock) {
    m.h.type = type;
    writeNumber(m.h.stock, static_cast<std::uint64_t>(stock));
    Byte len[2];
    writeNumber(len, sizeof(M));
    file.append(reinterpret_cast<const char*>(len), 2);
    file.append(reinterpret_cast<const char*>(&m), sizeof(M));
}
void putStock(std::string& file, const char* name, int stock) {
    StockInfo m{};
    std::memcpy(m.name, name, 8);
    put(file, m, 'R', stock);
}
void putAdd(std::string& file, int stock, std::uint64_t id, char side, int shares, int price) {
    AddOrder m{};
    writeNumber(m.id, id);
    m.side = side;
    writeNumber(m.shares, static_cast<std::uint64_t>(shares));
    writeNumber(m.price, static_cast<std::uint64_t>(price));
    put(file, m, 'A', stock);
}
template <typename M>
void putShares(std::string& file, char type, int stock, std::uint64_t id, int shares) {
    M m{};
    writeNumber(m.id, id);
    writeNumber(m.shares, static_cast<std::uint64_t>(shares));
    put(file, m, type, stock);
}
void play(const std::string& file, Engine& e) {
    forEachMessage(file.data(), file.size(),
                   [&](const char* m, std::size_t size) { e.onMessage(m, size); });
}

void numbersFromBytes() {
    Byte b[4] = {0, 0, 1, 44};
    CHECK(readNumber(b) == 300);
    Byte t[6];
    writeNumber(t, 34200000000123ull);
    CHECK(readNumber(t) == 34200000000123ull);
}

void everyMessageType() {
    std::string f;
    putStock(f, "MSFT    ", 1);
    putStock(f, "AAPL    ", 2);
    putAdd(f, 1, 50, 'B', 999, 990000);                 // other stock: must be ignored
    putAdd(f, 2, 1, 'B', 300, 1000000);                 // $100.00
    putAdd(f, 2, 2, 'S', 100, 1000100);                 // $100.01
    Engine e("AAPL", 100);
    play(f, e);
    CHECK(e.foundStock());
    CHECK(e.book().bestBid() == 10000 && e.book().bestAsk() == 10001);
    CHECK(std::abs(e.signals().imbalance - 0.5) < 1e-9);         // (300-100)/400
    CHECK(std::abs(e.signals().microprice - 10000.75) < 1e-9);   // near the weaker ask
    CHECK(e.decisions() == 0);

    f.clear();
    putShares<Executed>(f, 'E', 2, 2, 60);              // ask is now 40: 260/340 = 0.76
    play(f, e);
    CHECK(e.book().sharesAt('S', 10001) == 40);
    CHECK(e.decisions() == 1);
    CHECK(e.lastDecision().side == 'B' && e.lastDecision().cents == 10001);

    f.clear();
    putShares<Cancel>(f, 'X', 2, 1, 250);               // bid is now 50
    Replace r{};
    writeNumber(r.oldId, 2);
    writeNumber(r.newId, 3);
    writeNumber(r.shares, 70);
    writeNumber(r.price, 1000300);
    put(f, r, 'U', 2);
    play(f, e);
    CHECK(e.book().sharesAt('B', 10000) == 50);
    CHECK(e.book().bestAsk() == 10003);

    f.clear();
    Delete d{};
    writeNumber(d.id, 1);
    put(f, d, 'D', 2);
    play(f, e);
    CHECK(e.book().bestBid() == NONE);
    CHECK(e.signals().imbalance == 0);                  // one side empty: no signal
    CHECK(e.skipped() == 0);
}

void strangeInput() {
    std::string f;
    putStock(f, "AAPL    ", 1);
    putAdd(f, 1, 1, 'B', 100, 1000050);                 // half a cent
    putAdd(f, 1, 2, 'B', 100, 2000000001);              // absurd price
    putShares<Executed>(f, 'E', 1, 77, 10);             // unknown order
    Engine e("AAPL", 10);
    play(f, e);
    CHECK(e.skipped() == 3);
    CHECK(e.book().orderCount() == 0);

    std::string good;
    putStock(good, "AAPL    ", 1);
    putAdd(good, 1, 1, 'B', 100, 1000000);
    for (std::size_t cut = 0; cut < good.size(); cut++) {   // file ends at every possible byte
        std::vector<char> part(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(cut));
        Engine e2("AAPL", 10);
        forEachMessage(part.data(), part.size(),
                       [&](const char* m, std::size_t size) { e2.onMessage(m, size); });
        CHECK(e2.book().orderCount() == 0);
    }
    Engine e3("AAPL", 10);                              // a message shorter than its type says
    std::vector<char> tiny(sizeof(Header), 0);
    tiny[0] = 'A';
    CHECK(!e3.onMessage(tiny.data(), tiny.size()));
}

void noNewDuringReplay() {
    std::string f;
    putStock(f, "AAPL    ", 1);
    for (int i = 1; i <= 2000; i++) {
        putAdd(f, 1, static_cast<std::uint64_t>(i), i % 2 ? 'B' : 'S', 100,
               (i % 2 ? 10000 - i % 50 : 10001 + i % 50) * 100);
        if (i > 100) putShares<Executed>(f, 'E', 1, static_cast<std::uint64_t>(i - 100), 100);
    }
    Engine e("AAPL", 1000);
    long long before = news;
    play(f, e);
    CHECK(news == before);
    CHECK(e.skipped() == 0);
    CHECK(e.book().orderCount() == 100);
}

int main() {
    RUN(numbersFromBytes);
    RUN(everyMessageType);
    RUN(strangeInput);
    RUN(noNewDuringReplay);
    return testResult();
}
