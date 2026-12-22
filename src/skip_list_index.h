#pragma once

#include "common.h"
#include <random>

using namespace std;

// Data Structure 3: Probabilistic Skip List
// - Multi-level sorted linked list with promotion probability p = 0.5 (bit flip).
// - Eliminates tree rotations while maintaining O(log P) expected search/add/cancel.
// - Best Ask (lowest price): O(1) via head_->forward[0].
// - Max Price: O(log P) expected top-down traversal.
// - Range Depth Query: O(log P + K) jump to lowPrice, then iterative level-0 walk.
// - Uses raw SkipNode* and SkipNode** arrays (no STL containers).
class SkipListIndex : public IOrderBookIndex {
private:
    static const int MAX_LEVEL = 18; // Supports 2^18 = 262,144+ price levels efficiently

    struct SkipNode {
        PriceLevel level;
        int height;
        SkipNode** forward;

        SkipNode(int64_t price, int64_t qty, int h)
            : level{price, qty, 1}, height(h), forward(new SkipNode*[h]) {
            for (int i = 0; i < h; ++i) {
                forward[i] = nullptr;
            }
        }

        ~SkipNode() {
            delete[] forward;
        }
    };

    SkipNode* head_;
    int currentLevel_;
    size_t nodeCount_;
    size_t totalBytes_;
    mt19937 rng_;

    static size_t nodeSizeBytes(int h) {
        return sizeof(SkipNode) + static_cast<size_t>(h) * sizeof(SkipNode*);
    }

    // Geometric level generator with p = 0.5 (easy to tune, e.g., p = 0.25 in Viva).
    int randomLevel() {
        int lvl = 1;
        while ((rng_() & 1U) == 0U && lvl < MAX_LEVEL) {
            ++lvl;
        }
        return lvl;
    }

    // Finds the first node at level 0 with price >= target.
    SkipNode* findFirstGE(int64_t price) const {
        SkipNode* curr = head_;
        for (int i = currentLevel_ - 1; i >= 0; --i) {
            while (curr->forward[i] != nullptr && curr->forward[i]->level.price < price) {
                curr = curr->forward[i];
            }
        }
        return curr->forward[0];
    }

public:
    explicit SkipListIndex(uint32_t seed = 42)
        : head_(new SkipNode(0, 0, MAX_LEVEL)),
          currentLevel_(1),
          nodeCount_(0),
          totalBytes_(nodeSizeBytes(MAX_LEVEL)),
          rng_(seed) {}

    SkipListIndex(const SkipListIndex&) = delete;
    SkipListIndex& operator=(const SkipListIndex&) = delete;

    ~SkipListIndex() override {
        clear();
        delete head_;
        head_ = nullptr;
        totalBytes_ = 0;
    }

    string name() const override {
        return "SkipList";
    }

    void addOrder(int64_t price, int64_t qty) override {
        if (qty <= 0) return;

        SkipNode* update[MAX_LEVEL];
        SkipNode* curr = head_;

        for (int i = currentLevel_ - 1; i >= 0; --i) {
            while (curr->forward[i] != nullptr && curr->forward[i]->level.price < price) {
                curr = curr->forward[i];
            }
            update[i] = curr;
        }

        curr = curr->forward[0];

        // Existing price level: aggregate volume and order count.
        if (curr != nullptr && curr->level.price == price) {
            curr->level.totalVolume += qty;
            curr->level.orderCount += 1;
            return;
        }

        // New price level: roll random tower height and splice pointers.
        int newLevel = randomLevel();
        if (newLevel > currentLevel_) {
            for (int i = currentLevel_; i < newLevel; ++i) {
                update[i] = head_;
            }
            currentLevel_ = newLevel;
        }

        SkipNode* newNode = new SkipNode(price, qty, newLevel);
        for (int i = 0; i < newLevel; ++i) {
            newNode->forward[i] = update[i]->forward[i];
            update[i]->forward[i] = newNode;
        }

        ++nodeCount_;
        totalBytes_ += nodeSizeBytes(newLevel);
    }

    bool cancelOrder(int64_t price, int64_t qty) override {
        SkipNode* update[MAX_LEVEL];
        SkipNode* curr = head_;

        for (int i = currentLevel_ - 1; i >= 0; --i) {
            while (curr->forward[i] != nullptr && curr->forward[i]->level.price < price) {
                curr = curr->forward[i];
            }
            update[i] = curr;
        }

        SkipNode* target = curr->forward[0];
        if (target == nullptr || target->level.price != price) {
            return false;
        }

        if (qty <= 0) {
            return true;
        }

        if (qty >= target->level.totalVolume) {
            // Unlink node from every level it participates in.
            for (int i = 0; i < target->height; ++i) {
                if (update[i]->forward[i] != target) break;
                update[i]->forward[i] = target->forward[i];
            }

            totalBytes_ -= nodeSizeBytes(target->height);
            delete target;
            --nodeCount_;

            while (currentLevel_ > 1 && head_->forward[currentLevel_ - 1] == nullptr) {
                --currentLevel_;
            }
        } else {
            target->level.totalVolume -= qty;
            if (target->level.orderCount > 1) {
                target->level.orderCount -= 1;
            }
        }
        return true;
    }

    bool lookupPrice(int64_t price, int64_t& outVolume, int32_t& outCount) const override {
        SkipNode* node = findFirstGE(price);
        if (node == nullptr || node->level.price != price) {
            return false;
        }
        outVolume = node->level.totalVolume;
        outCount = node->level.orderCount;
        return true;
    }

    bool getBestPrice(int64_t& outPrice, int64_t& outVolume) const override {
        SkipNode* first = head_->forward[0];
        if (first == nullptr) return false;
        outPrice = first->level.price;
        outVolume = first->level.totalVolume;
        return true;
    }

    bool getMaxPrice(int64_t& outPrice, int64_t& outVolume) const override {
        if (nodeCount_ == 0) return false;
        SkipNode* curr = head_;
        for (int i = currentLevel_ - 1; i >= 0; --i) {
            while (curr->forward[i] != nullptr) {
                curr = curr->forward[i];
            }
        }
        if (curr == head_) return false;
        outPrice = curr->level.price;
        outVolume = curr->level.totalVolume;
        return true;
    }

    int64_t rangeDepthQuery(int64_t lowPrice, int64_t highPrice) const override {
        if (nodeCount_ == 0 || lowPrice > highPrice) return 0;

        SkipNode* curr = findFirstGE(lowPrice);
        int64_t total = 0;
        while (curr != nullptr && curr->level.price <= highPrice) {
            total += curr->level.totalVolume;
            curr = curr->forward[0];
        }
        return total;
    }

    void clear() override {
        if (head_ == nullptr) return;
        SkipNode* curr = head_->forward[0];
        while (curr != nullptr) {
            SkipNode* next = curr->forward[0];
            delete curr;
            curr = next;
        }
        for (int i = 0; i < MAX_LEVEL; ++i) {
            head_->forward[i] = nullptr;
        }
        currentLevel_ = 1;
        nodeCount_ = 0;
        totalBytes_ = nodeSizeBytes(MAX_LEVEL);
    }

    size_t levelCount() const override {
        return nodeCount_;
    }

    size_t memoryUsageBytes() const override {
        return (nodeCount_ == 0) ? 0 : totalBytes_;
    }

    // Utility for diagnostics and Viva demonstration.
    int maxActiveLevel() const {
        return currentLevel_;
    }
};
