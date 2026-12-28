#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include "lob/book.h"
#include "lob/bytes.h"
#include "lob/messages.h"

struct Signals {
    double imbalance = 0;       // from -1 (all sellers) to +1 (all buyers)
    double microprice = 0;      // fair price in cents, pulled towards the weaker side
};

struct Decision {               // a pretend order. Nothing is ever sent anywhere.
    std::uint64_t time;
    char side;
    int cents;
};

class Engine {
public:
    Engine(const std::string& stockName, int maxOrders) : book_(maxOrders) {
        std::memset(name, ' ', sizeof(name));                    // ITCH pads with spaces
        std::memcpy(name, stockName.data(), stockName.size() < 8 ? stockName.size() : 8);
    }

    // Returns true if the message was an order message for our stock.
    bool onMessage(const char* msg, std::size_t size) {
        if (size < sizeof(Header)) return false;
        const Header* h = reinterpret_cast<const Header*>(msg);  // no copy, just look

        if (h->type == 'R' && size >= sizeof(StockInfo)) {
            const StockInfo* m = reinterpret_cast<const StockInfo*>(msg);
            if (std::memcmp(m->name, name, 8) == 0) stock = static_cast<int>(readNumber(h->stock));
            return false;
        }
        if (static_cast<int>(readNumber(h->stock)) != stock) return false;

        bool ok = false;
        switch (h->type) {
            case 'A':
            case 'F': {
                if (size < sizeof(AddOrder)) return false;
                const AddOrder* m = reinterpret_cast<const AddOrder*>(msg);
                int cents = 0;
                ok = toCents(readNumber(m->price), cents) &&
                     book_.add(readNumber(m->id), m->side, cents, toShares(m->shares));
                break;
            }
            case 'E':
            case 'C': {
                if (size < sizeof(Executed)) return false;
                const Executed* m = reinterpret_cast<const Executed*>(msg);
                ok = book_.reduce(readNumber(m->id), toShares(m->shares));
                break;
            }
            case 'X': {
                if (size < sizeof(Cancel)) return false;
                const Cancel* m = reinterpret_cast<const Cancel*>(msg);
                ok = book_.reduce(readNumber(m->id), toShares(m->shares));
                break;
            }
            case 'D': {
                if (size < sizeof(Delete)) return false;
                const Delete* m = reinterpret_cast<const Delete*>(msg);
                ok = book_.remove(readNumber(m->id));
                break;
            }
            case 'U': {
                if (size < sizeof(Replace)) return false;
                const Replace* m = reinterpret_cast<const Replace*>(msg);
                int cents = 0;
                if (toCents(readNumber(m->price), cents)) {
                    ok = book_.replace(readNumber(m->oldId), readNumber(m->newId), cents,
                                       toShares(m->shares));
                } else {
                    book_.remove(readNumber(m->oldId));   // the old order is gone anyway
                }
                break;
            }
            default:
                return false;                             // a type we don't need
        }

        if (!ok) skipped_++;
        updateSignals();
        decide(readNumber(h->time));
        return true;
    }

    const Book& book() const { return book_; }
    const Signals& signals() const { return signals_; }
    bool foundStock() const { return stock != -1; }
    long long skipped() const { return skipped_; }        // orders we could not store or find
    long long decisions() const { return decisions_; }
    const Decision& lastDecision() const { return last_; }

private:
    // ITCH prices are in 1/10000 dollar, so 100 units are one cent.
    // Fails for prices with a fraction of a cent and for absurdly big ones.
    static bool toCents(std::uint64_t price, int& cents) {
        if (price % 100 != 0 || price > 2000000000) return false;
        cents = static_cast<int>(price / 100);
        return true;
    }

    // 0 for a size that can't be real. The book refuses 0.
    static int toShares(const Byte (&bytes)[4]) {
        std::uint64_t n = readNumber(bytes);
        return n <= 1000000000 ? static_cast<int>(n) : 0;
    }

    void updateSignals() {
        int bid = book_.bestBid(), ask = book_.bestAsk();
        if (bid == NONE || ask == NONE) { signals_ = {}; return; }
        double bidShares = static_cast<double>(book_.sharesAt('B', bid));
        double askShares = static_cast<double>(book_.sharesAt('S', ask));
        double total = bidShares + askShares;
        signals_.imbalance = (bidShares - askShares) / total;
        signals_.microprice = (bid * askShares + ask * bidShares) / total;
    }

    // Many more buyers than sellers and a 1 cent gap: pretend to buy (and the reverse).
    // It only acts when the signal changes, not again on every message.
    void decide(std::uint64_t time) {
        char want = 0;
        int bid = book_.bestBid(), ask = book_.bestAsk();
        if (bid != NONE && ask != NONE && ask - bid <= 1) {
            if (signals_.imbalance > 0.7) want = 'B';
            if (signals_.imbalance < -0.7) want = 'S';
        }
        if (want != 0 && want != lastWant) {
            last_ = {time, want, want == 'B' ? ask : bid};
            decisions_++;
        }
        lastWant = want;
    }

    Book book_;
    char name[8];
    int stock = -1;                                       // not known until its 'R' message
    Signals signals_;
    Decision last_{0, 0, 0};
    char lastWant = 0;
    long long decisions_ = 0;
    long long skipped_ = 0;
};
