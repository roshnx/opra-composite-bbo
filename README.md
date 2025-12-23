

A small C++ prototype of an **OPRA composite order book** that maintains the current **best bid** and **best ask** across multiple options exchanges.

The core idea is:
- Keep per-exchange bid/ask quotes.
- Maintain a composite **best bid** (max price) and **best ask** (min price).
- Aggregate size at the best price level across all exchanges matching that price.
- Track which exchanges are currently contributing to the best level via a bitmask.

## What’s in this repo

- `main.cpp`
  - `enum class OPRAExg`: exchange identifiers.
  - `OptQuoteMsg`: an incoming quote message (exchange, bid/ask price + size).
  - `OptCompPrice`: composite price level (price, aggregated size, exchange bitmask).
  - `CompOrderBook`: stores per-exchange quotes and updates composite best bid/ask.
  - `main()`: a simple “basic test” that inserts a quote and asserts the composite results.
