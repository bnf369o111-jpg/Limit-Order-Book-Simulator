#include <algorithm>
#include <chrono>
#include <exception>
#include <iomanip>
#include <iostream>
#include <vector>
#include "lob/engine.h"
#include "lob/mapped_file.h"
#include "lob/replay.h"

static void printPrice(int cents) {
    if (cents == NONE) { std::cout << "none"; return; }
    std::cout << cents / 100 << "." << std::setw(2) << std::setfill('0') << cents % 100
              << std::setfill(' ');
}

static int run(const char* path, const char* stock) {

    using Clock = std::chrono::steady_clock;
    MappedFile file(path);
    Engine engine(stock, 1000000);              // room for 1 million waiting orders

    // First pass: only count. It also brings the file's pages into memory,
    // so page faults don't disturb the timing below.
    std::size_t total = 0;
    forEachMessage(file.data(), file.size(), [&](const char*, std::size_t) { total++; });

    std::vector<int> times;
    times.reserve(total);                       // no growing while we measure

    // Second pass: the real work.
    forEachMessage(file.data(), file.size(), [&](const char* msg, std::size_t size) {
        auto a = Clock::now();
        bool ours = engine.onMessage(msg, size);
        auto b = Clock::now();
        if (ours) times.push_back(static_cast<int>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(b - a).count()));
    });

    if (!engine.foundStock()) {
        std::cerr << "Stock " << stock << " is not in this file\n";
        return 1;
    }
    const Book& book = engine.book();
    std::cout << total << " messages in the file, " << times.size() << " for " << stock << "\n"
              << engine.skipped() << " skipped (price outside the window, or unknown order)\n"
              << book.orderCount() << " orders still waiting\n\n";

    std::cout << "Best bid:   ";
    printPrice(book.bestBid());
    if (book.bestBid() != NONE) std::cout << " x " << book.sharesAt('B', book.bestBid());
    std::cout << "\nBest ask:   ";
    printPrice(book.bestAsk());
    if (book.bestAsk() != NONE) std::cout << " x " << book.sharesAt('S', book.bestAsk());
    std::cout << std::fixed << std::setprecision(3)
              << "\nImbalance:  " << engine.signals().imbalance
              << "\nMicroprice: " << engine.signals().microprice / 100
              << "\nDecisions:  " << engine.decisions();
    if (engine.decisions() > 0) {
        std::cout << " (last: " << (engine.lastDecision().side == 'B' ? "buy at " : "sell at ");
        printPrice(engine.lastDecision().cents);
        std::cout << ")";
    }
    std::cout << "\n";

    if (times.empty()) return 0;
    std::sort(times.begin(), times.end());
    auto percentile = [&](double p) {
        return times[static_cast<std::size_t>(p / 100 * static_cast<double>(times.size() - 1))];
    };
    std::cout << "\nTime per message, in nanoseconds (includes the clock itself)\n"
              << "p50   " << percentile(50) << "\n"
              << "p99   " << percentile(99) << "\n"
              << "p99.9 " << percentile(99.9) << "\n"
              << "max   " << times.back() << "\n";
    return 0;

}

int main(int argc, char* argv[]) {

    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <itch file> <stock>\n"
                  << "Like:  " << argv[0] << " data/sample.itch AAPL\n";
        return 1;
    }
    
    try {
        return run(argv[1], argv[2]);
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        return 1;
    }

}
