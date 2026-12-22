#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

using namespace std;

// Represents a single aggregated price level in the sell-side limit order book.
// Prices are stored in fixed-point integer ticks (e.g., 10050 = $100.50).
struct PriceLevel {
    int64_t price;
    int64_t totalVolume;
    int32_t orderCount;
};

// Raw order record loaded from data/orders_<pattern>_100k.csv
struct OrderRecord {
    int64_t orderId;
    int64_t price;
    int64_t qty;
};

// Mixed benchmark operation types loaded from data/ops_20k_<pattern>.csv
enum OpType {
    OP_ADD,
    OP_CANCEL,
    OP_LOOKUP,
    OP_RANGE
};

struct Operation {
    OpType type;
    int64_t price;      // Used as lowPrice for OP_RANGE
    int64_t qty;        // Used for OP_ADD and OP_CANCEL
    int64_t highPrice;  // Used only for OP_RANGE
};

// Common interface implemented from scratch by all three data structures
// so the benchmark harness evaluates them under identical conditions.
class IOrderBookIndex {
public:
    virtual ~IOrderBookIndex() {}

    virtual string name() const = 0;

    // Insert a new price level or add volume to an existing price level.
    virtual void addOrder(int64_t price, int64_t qty) = 0;

    // Subtract qty from the price level. Removes the level if volume reaches 0.
    // Returns true if the price level existed, false otherwise.
    virtual bool cancelOrder(int64_t price, int64_t qty) = 0;

    // Exact price lookup. Returns true and populates outputs if found.
    virtual bool lookupPrice(int64_t price, int64_t& outVolume, int32_t& outCount) const = 0;

    // Sell-side best ask = lowest active price level. Returns false if empty.
    virtual bool getBestPrice(int64_t& outPrice, int64_t& outVolume) const = 0;

    // Highest active price level. Returns false if empty.
    virtual bool getMaxPrice(int64_t& outPrice, int64_t& outVolume) const = 0;

    // Sum of totalVolume across all active levels with lowPrice <= price <= highPrice.
    virtual int64_t rangeDepthQuery(int64_t lowPrice, int64_t highPrice) const = 0;

    // Free all internal memory and reset the structure to empty.
    virtual void clear() = 0;

    // Number of unique active price levels (P).
    virtual size_t levelCount() const = 0;

    // Exact internal heap memory currently allocated (bytes).
    virtual size_t memoryUsageBytes() const = 0;
};
