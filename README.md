# Limit order book replay in C++

A C++17 program that replays market data in the NASDAQ ITCH 5.0 format, rebuilds one stock's order book message by message, and computes two signals after every update.

## Results

Measured on a MacBook Air, on made-up data (see [How it was measured](#how-it-was-measured)).

| | Result |
|---|---|
| Time per message, p50 | under 100 ns (the clock shows one tick, about 42 ns) |
| Time per message, p99 | 125 ns |
| Time per message, p99.9 | 709 ns |
| Time per message, max | 7,792 ns |
| Messages per second | not measured on the Mac yet |
| Memory taken with `new` during the replay | none (checked by a test) |
| Differences from a simple `std::map` book | 0 in 300,000 random operations |

These times cover reading one message, updating the book, computing the signals and making a pretend decision. There is no network and no real order, so they can't be compared with a trading system's full reaction time.

## How it works

```
data file  ──►  parser  ──►  order book  ──►  output
(ITCH 5.0)      replay.h     book.h           engine.h
                engine.h                      best bid and ask, imbalance,
                                              microprice, pretend decision
```

1. `replay.h` finds the next message in the file.
2. `engine.h` looks at its type letter and calls `add`, `reduce`, `remove` or `replace`.
3. `book.h` changes the order's queue and fixes the best price.
4. `engine.h` computes the signals from the best bid and ask, then decides.

The program doesn't match orders. The exchange already did that, and its messages say what happened ("order 7 traded 100 shares"). The job here is to keep an exact copy of its book.

## Build and run

You need CMake 3.16 or newer and a C++17 compiler, on macOS or Linux.

```
cmake -S . -B build
cmake --build build
cd build && ctest && cd ..

mkdir -p data
./build/make_data data/sample.itch 3000000
./build/replay data/sample.itch AAPL
```

`make_data` writes a made-up file with `AAPL`, `MSFT` and `TSLA`.

## Design choices

| Choice | Reason |
|---|---|
| Prices are whole cents in an `int` | Decimal numbers like 0.1 aren't exact in a `double`, so equal prices might not compare as equal. |
| One array of 65,536 prices per side | The price gives the position directly, so there is no search. A `std::map` walks from node to node through memory. |
| All orders in one pool, allocated at the start | Calling `new` for each order can be slow at unpredictable moments. |
| Orders at one price are linked by `prev` and `next` | An order can leave from the middle of its queue without moving the others. |
| Order id to pool slot in one flat hash table | A cancel only gives the order's id, so finding it must be quick. Everything is in one array, with no `new` per order. |
| An order is exactly 32 bytes | Two fit in a 64-byte cache line, and none is split across two. |
| The file is mapped into memory with `mmap` | Messages are read where they are, without copying them first. |

### What each operation costs

| Operation | Work | Cost |
|---|---|---|
| Add | one hash insert, then join the back of a queue | O(1) on average |
| Execute or partial cancel | one hash lookup, then subtract shares | O(1) on average |
| Full cancel | one hash lookup, then leave the queue | O(1) on average |

If a cancel or trade empties the best price, the book walks to the next price that has orders. That is usually a few steps, but it takes longer if there is a big gap.

## How it was checked

- 300,000 random operations run on this book and on a simple `std::map` book. After each one, the test compares the best bid, the best ask, the number of orders, and the shares and first order at one price.
- Tests for every message type, for damaged input, and for orders the book must refuse.
- One test counts every `new` and checks that the replay does none.
- The tests run with the address and undefined behaviour sanitizers.

## How it was measured

| | |
|---|---|
| Computer | MacBook Air |
| Compiler | Apple Clang 21, CMake Release build (`-O3 -DNDEBUG`) |
| Data | made-up ITCH file from `make_data`, 3,000,000 messages for 3 stocks |
| Timed messages | the 998,443 messages for AAPL |
| Clock | `std::chrono::steady_clock`, read before and after each message |

- The file is read once before timing, so loading it from disk isn't counted.
- The times include the clock calls themselves.
- The Mac's clock ticks about every 42 ns, so small times are rough.
- Messages per second is measured in a separate run with a single timer, because timing each message slows the program down. The "all file messages" figure is higher because messages for other stocks are skipped quickly.

For comparison, a cloud machine (Intel Xeon, Linux, GCC 13.3) gave a p50 of about 175 ns, a p99 of about 360 ns, a p99.9 of about 415 ns, and about 11 million AAPL messages per second.

## Limitations

- The data is made up. The program has not been run on a real NASDAQ file yet.
- It follows one stock at a time.
- The price window is fixed. It is centred on the first order and reaches about $327 either way. Orders outside it are refused and counted as skipped. If the real best price is outside, the best price shown is wrong.
- Prices with a fraction of a cent are skipped, so it doesn't suit stocks under $1.
- It ran on an ordinary laptop with other programs running, so the slowest times include interruptions from the system.
- The signals haven't been tested as predictors of price.
