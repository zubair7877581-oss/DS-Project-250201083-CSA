#pragma once

#include "common.h"

using namespace std;

// Data Structure 2: AVL Tree (Strictly Height-Balanced BST)
// - Guarantees |balanceFactor(node)| <= 1 for every node via LL, RR, LR, RL rotations.
// - Search / Add / Cancel / Best / Max: O(log P) worst-case across all price patterns.
// - Range Depth Query: O(log P + K) pruned in-order traversal.
// - Space: O(P) with left, right, and height overhead per node.
class AVLTreeIndex : public IOrderBookIndex {
private:
    struct AVLNode {
        PriceLevel level;
        int height;
        AVLNode* left;
        AVLNode* right;

        AVLNode(int64_t price, int64_t qty)
            : level{price, qty, 1}, height(1), left(nullptr), right(nullptr) {}
    };

    AVLNode* root_;
    size_t nodeCount_;

    static int nodeHeight(AVLNode* n) {
        return (n != nullptr) ? n->height : 0;
    }

    static int maxInt(int a, int b) {
        return (a > b) ? a : b;
    }

    static void updateHeight(AVLNode* n) {
        if (n != nullptr) {
            n->height = 1 + maxInt(nodeHeight(n->left), nodeHeight(n->right));
        }
    }

    static int balanceFactor(AVLNode* n) {
        return (n != nullptr) ? (nodeHeight(n->left) - nodeHeight(n->right)) : 0;
    }

    // Right rotation (fixes Left-Left imbalance)
    static AVLNode* rotateRight(AVLNode* y) {
        AVLNode* x = y->left;
        AVLNode* t2 = x->right;

        x->right = y;
        y->left = t2;

        updateHeight(y);
        updateHeight(x);
        return x;
    }

    // Left rotation (fixes Right-Right imbalance)
    static AVLNode* rotateLeft(AVLNode* x) {
        AVLNode* y = x->right;
        AVLNode* t2 = y->left;

        y->left = x;
        x->right = t2;

        updateHeight(x);
        updateHeight(y);
        return y;
    }

    // Restores AVL height balance after insertion or deletion.
    static AVLNode* rebalance(AVLNode* node) {
        updateHeight(node);
        int bf = balanceFactor(node);

        // Left-heavy
        if (bf > 1) {
            if (balanceFactor(node->left) < 0) {
                node->left = rotateLeft(node->left); // LR case
            }
            return rotateRight(node); // LL case
        }

        // Right-heavy
        if (bf < -1) {
            if (balanceFactor(node->right) > 0) {
                node->right = rotateRight(node->right); // RL case
            }
            return rotateLeft(node); // RR case
        }

        return node;
    }

    static AVLNode* findMin(AVLNode* node) {
        while (node != nullptr && node->left != nullptr) {
            node = node->left;
        }
        return node;
    }

    static AVLNode* findMax(AVLNode* node) {
        while (node != nullptr && node->right != nullptr) {
            node = node->right;
        }
        return node;
    }

    AVLNode* insertNode(AVLNode* node, int64_t price, int64_t qty) {
        if (node == nullptr) {
            ++nodeCount_;
            return new AVLNode(price, qty);
        }

        if (price < node->level.price) {
            node->left = insertNode(node->left, price, qty);
        } else if (price > node->level.price) {
            node->right = insertNode(node->right, price, qty);
        } else {
            // Existing price level: aggregate volume and order count.
            node->level.totalVolume += qty;
            node->level.orderCount += 1;
            return node;
        }

        return rebalance(node);
    }

    // Unconditionally removes the node matching exact price (used for successor removal).
    AVLNode* removeExactNode(AVLNode* node, int64_t price) {
        if (node == nullptr) return nullptr;

        if (price < node->level.price) {
            node->left = removeExactNode(node->left, price);
        } else if (price > node->level.price) {
            node->right = removeExactNode(node->right, price);
        } else {
            if (node->left == nullptr || node->right == nullptr) {
                AVLNode* child = (node->left != nullptr) ? node->left : node->right;
                delete node;
                --nodeCount_;
                return child;
            }
            AVLNode* succ = findMin(node->right);
            node->level = succ->level;
            node->right = removeExactNode(node->right, succ->level.price);
        }

        return rebalance(node);
    }

    AVLNode* cancelNode(AVLNode* node, int64_t price, int64_t qty, bool& found) {
        if (node == nullptr) return nullptr;

        if (price < node->level.price) {
            node->left = cancelNode(node->left, price, qty, found);
        } else if (price > node->level.price) {
            node->right = cancelNode(node->right, price, qty, found);
        } else {
            found = true;
            if (qty <= 0) {
                return node;
            }
            if (qty >= node->level.totalVolume) {
                // Remove empty price level.
                if (node->left == nullptr || node->right == nullptr) {
                    AVLNode* child = (node->left != nullptr) ? node->left : node->right;
                    delete node;
                    --nodeCount_;
                    return child;
                }
                AVLNode* succ = findMin(node->right);
                node->level = succ->level;
                node->right = removeExactNode(node->right, succ->level.price);
            } else {
                node->level.totalVolume -= qty;
                if (node->level.orderCount > 1) {
                    node->level.orderCount -= 1;
                }
                return node;
            }
        }

        return rebalance(node);
    }

    static int64_t rangeSum(AVLNode* node, int64_t lowPrice, int64_t highPrice) {
        if (node == nullptr) return 0;

        int64_t total = 0;
        if (node->level.price > lowPrice) {
            total += rangeSum(node->left, lowPrice, highPrice);
        }
        if (node->level.price >= lowPrice && node->level.price <= highPrice) {
            total += node->level.totalVolume;
        }
        if (node->level.price < highPrice) {
            total += rangeSum(node->right, lowPrice, highPrice);
        }
        return total;
    }

    static void destroyTree(AVLNode* node) {
        if (node == nullptr) return;
        destroyTree(node->left);
        destroyTree(node->right);
        delete node;
    }

public:
    AVLTreeIndex() : root_(nullptr), nodeCount_(0) {}

    AVLTreeIndex(const AVLTreeIndex&) = delete;
    AVLTreeIndex& operator=(const AVLTreeIndex&) = delete;

    ~AVLTreeIndex() override {
        clear();
    }

    string name() const override {
        return "AVLTree";
    }

    void addOrder(int64_t price, int64_t qty) override {
        if (qty <= 0) return;
        root_ = insertNode(root_, price, qty);
    }

    bool cancelOrder(int64_t price, int64_t qty) override {
        bool found = false;
        root_ = cancelNode(root_, price, qty, found);
        return found;
    }

    bool lookupPrice(int64_t price, int64_t& outVolume, int32_t& outCount) const override {
        AVLNode* curr = root_;
        while (curr != nullptr) {
            if (price < curr->level.price) {
                curr = curr->left;
            } else if (price > curr->level.price) {
                curr = curr->right;
            } else {
                outVolume = curr->level.totalVolume;
                outCount = curr->level.orderCount;
                return true;
            }
        }
        return false;
    }

    bool getBestPrice(int64_t& outPrice, int64_t& outVolume) const override {
        AVLNode* minNode = findMin(root_);
        if (minNode == nullptr) return false;
        outPrice = minNode->level.price;
        outVolume = minNode->level.totalVolume;
        return true;
    }

    bool getMaxPrice(int64_t& outPrice, int64_t& outVolume) const override {
        AVLNode* maxNode = findMax(root_);
        if (maxNode == nullptr) return false;
        outPrice = maxNode->level.price;
        outVolume = maxNode->level.totalVolume;
        return true;
    }

    int64_t rangeDepthQuery(int64_t lowPrice, int64_t highPrice) const override {
        if (root_ == nullptr || lowPrice > highPrice) return 0;
        return rangeSum(root_, lowPrice, highPrice);
    }

    void clear() override {
        destroyTree(root_);
        root_ = nullptr;
        nodeCount_ = 0;
    }

    size_t levelCount() const override {
        return nodeCount_;
    }

    size_t memoryUsageBytes() const override {
        return nodeCount_ * sizeof(AVLNode);
    }

    // Utility for diagnostics and Viva demonstration.
    int height() const {
        return nodeHeight(root_);
    }
};
