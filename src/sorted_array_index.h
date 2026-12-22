#pragma once

#include "common.h"
#include <cstring>

using namespace std;

// Data Structure 1: Sorted Dynamic Array
// - Uses raw heap memory (PriceLevel*) with manual capacity doubling (no std::vector).
// - Keeps price levels sorted in ascending order (index 0 = Best Ask / lowest price).
// - Search/Lookup: O(log P) binary search
// - Insert/Delete new level: O(P) using memmove shift
// - Best/Max Price: O(1)
// - Range Depth Query: O(log P + K) cache-friendly sequential scan
class SortedArrayIndex : public IOrderBookIndex {
private:
    PriceLevel* data_;
    size_t size_;
    size_t capacity_;

    static const size_t INITIAL_CAPACITY = 16;

    // Returns the first index where data_[idx].price >= price (or size_ if none).
    size_t lowerBound(int64_t price) const {
        size_t lo = 0;
        size_t hi = size_;
        while (lo < hi) {
            size_t mid = lo + (hi - lo) / 2;
            if (data_[mid].price < price) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return lo;
    }

    // Doubles allocated capacity when the array becomes full.
    void grow() {
        size_t newCapacity = (capacity_ == 0) ? INITIAL_CAPACITY : capacity_ * 2;
        PriceLevel* newData = new PriceLevel[newCapacity];
        if (size_ > 0) {
            memcpy(newData, data_, size_ * sizeof(PriceLevel));
        }
        delete[] data_;
        data_ = newData;
        capacity_ = newCapacity;
    }

public:
    SortedArrayIndex() : data_(nullptr), size_(0), capacity_(0) {}

    // Disable copying to prevent accidental shallow-copy double free.
    SortedArrayIndex(const SortedArrayIndex&) = delete;
    SortedArrayIndex& operator=(const SortedArrayIndex&) = delete;

    ~SortedArrayIndex() override {
        clear();
    }

    string name() const override {
        return "SortedArray";
    }

    void addOrder(int64_t price, int64_t qty) override {
        if (qty <= 0) return;

        size_t idx = lowerBound(price);

        // Existing price level: aggregate volume and increment order count.
        if (idx < size_ && data_[idx].price == price) {
            data_[idx].totalVolume += qty;
            data_[idx].orderCount += 1;
            return;
        }

        // New price level: grow if needed, shift suffix right with memmove.
        if (size_ == capacity_) {
            grow();
        }
        if (idx < size_) {
            memmove(&data_[idx + 1], &data_[idx], (size_ - idx) * sizeof(PriceLevel));
        }

        data_[idx].price = price;
        data_[idx].totalVolume = qty;
        data_[idx].orderCount = 1;
        ++size_;
    }

    bool cancelOrder(int64_t price, int64_t qty) override {
        size_t idx = lowerBound(price);
        if (idx >= size_ || data_[idx].price != price) {
            return false;
        }

        if (qty <= 0) {
            return true;
        }

        if (qty >= data_[idx].totalVolume) {
            // Level becomes empty: shift suffix left with memmove.
            if (idx + 1 < size_) {
                memmove(&data_[idx], &data_[idx + 1], (size_ - idx - 1) * sizeof(PriceLevel));
            }
            --size_;
        } else {
            data_[idx].totalVolume -= qty;
            if (data_[idx].orderCount > 1) {
                data_[idx].orderCount -= 1;
            }
        }
        return true;
    }

    bool lookupPrice(int64_t price, int64_t& outVolume, int32_t& outCount) const override {
        size_t idx = lowerBound(price);
        if (idx >= size_ || data_[idx].price != price) {
            return false;
        }
        outVolume = data_[idx].totalVolume;
        outCount = data_[idx].orderCount;
        return true;
    }

    bool getBestPrice(int64_t& outPrice, int64_t& outVolume) const override {
        if (size_ == 0) return false;
        outPrice = data_[0].price;
        outVolume = data_[0].totalVolume;
        return true;
    }

    bool getMaxPrice(int64_t& outPrice, int64_t& outVolume) const override {
        if (size_ == 0) return false;
        outPrice = data_[size_ - 1].price;
        outVolume = data_[size_ - 1].totalVolume;
        return true;
    }

    int64_t rangeDepthQuery(int64_t lowPrice, int64_t highPrice) const override {
        if (size_ == 0 || lowPrice > highPrice) return 0;

        size_t idx = lowerBound(lowPrice);
        int64_t total = 0;
        while (idx < size_ && data_[idx].price <= highPrice) {
            total += data_[idx].totalVolume;
            ++idx;
        }
        return total;
    }

    void clear() override {
        delete[] data_;
        data_ = nullptr;
        size_ = 0;
        capacity_ = 0;
    }

    size_t levelCount() const override {
        return size_;
    }

    size_t memoryUsageBytes() const override {
        return capacity_ * sizeof(PriceLevel);
    }
};
