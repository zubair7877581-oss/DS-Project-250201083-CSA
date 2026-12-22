#include "avl_tree_index.h"
#include "benchmark.h"
#include "common.h"
#include "dataset_io.h"
#include "skip_list_index.h"
#include "sorted_array_index.h"
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

using namespace std;

static void printBookStats(const SortedArrayIndex& arr,
                           const AVLTreeIndex& avl,
                           const SkipListIndex& skip) {
    int64_t bestP = 0, bestV = 0, maxP = 0, maxV = 0;
    cout << "\n--- Side-by-Side Order Book Status ---\n";
    cout << "SortedArray : levels=" << arr.levelCount()
         << ", mem=" << arr.memoryUsageBytes() << " B";
    if (arr.getBestPrice(bestP, bestV)) cout << ", bestAsk=" << bestP << " (vol=" << bestV << ")";
    if (arr.getMaxPrice(maxP, maxV))    cout << ", maxPrice=" << maxP << " (vol=" << maxV << ")";
    cout << '\n';

    cout << "AVLTree     : levels=" << avl.levelCount()
         << ", mem=" << avl.memoryUsageBytes() << " B"
         << ", height=" << avl.height();
    if (avl.getBestPrice(bestP, bestV)) cout << ", bestAsk=" << bestP << " (vol=" << bestV << ")";
    cout << '\n';

    cout << "SkipList    : levels=" << skip.levelCount()
         << ", mem=" << skip.memoryUsageBytes() << " B"
         << ", maxLevel=" << skip.maxActiveLevel();
    if (skip.getBestPrice(bestP, bestV)) cout << ", bestAsk=" << bestP << " (vol=" << bestV << ")";
    cout << '\n';
}

static void interactiveVivaDemo(const string& dataDir) {
    SortedArrayIndex arr;
    AVLTreeIndex avl;
    SkipListIndex skip;

    int choice = -1;
    while (choice != 0) {
        cout << "\n=== Interactive Order Book Demo (All 3 DS Synced) ===\n"
             << "1. Add order (price, qty)\n"
             << "2. Cancel order (price, qty)\n"
             << "3. Lookup price\n"
             << "4. Best (Lowest) & Max (Highest) price\n"
             << "5. Range depth query [lowPrice, highPrice]\n"
             << "6. Load sample dataset (data/sample_orders.csv)\n"
             << "7. Show side-by-side status & memory\n"
             << "8. Clear all books\n"
             << "0. Back to main menu\n"
             << "Choice: ";
        if (!(cin >> choice)) {
            cin.clear();
            cin.ignore(10000, '\n');
            continue;
        }

        if (choice == 1) {
            int64_t p, q;
            cout << "Enter price (ticks) and qty: ";
            cin >> p >> q;
            arr.addOrder(p, q);
            avl.addOrder(p, q);
            skip.addOrder(p, q);
            cout << "Added (" << p << ", " << q << ") to all 3 structures.\n";
        } else if (choice == 2) {
            int64_t p, q;
            cout << "Enter price (ticks) and qty to cancel: ";
            cin >> p >> q;
            bool r1 = arr.cancelOrder(p, q);
            bool r2 = avl.cancelOrder(p, q);
            bool r3 = skip.cancelOrder(p, q);
            cout << "Cancel result -> SortedArray: " << (r1 ? "OK" : "MISS")
                 << ", AVLTree: " << (r2 ? "OK" : "MISS")
                 << ", SkipList: " << (r3 ? "OK" : "MISS") << '\n';
        } else if (choice == 3) {
            int64_t p, v1 = 0, v2 = 0, v3 = 0;
            int32_t c1 = 0, c2 = 0, c3 = 0;
            cout << "Enter price (ticks) to lookup: ";
            cin >> p;
            bool f1 = arr.lookupPrice(p, v1, c1);
            bool f2 = avl.lookupPrice(p, v2, c2);
            bool f3 = skip.lookupPrice(p, v3, c3);
            if (f1 && f2 && f3) {
                cout << "Found @ " << p << " -> Volume=" << v1
                     << ", Orders=" << c1 << " (matched across all 3 DS)\n";
            } else {
                cout << "Price " << p << " not found.\n";
            }
        } else if (choice == 4) {
            int64_t bp = 0, bv = 0, mp = 0, mv = 0;
            if (arr.getBestPrice(bp, bv)) {
                arr.getMaxPrice(mp, mv);
                cout << "Best Ask (Lowest) : " << bp << " (vol=" << bv << ")\n";
                cout << "Highest Price     : " << mp << " (vol=" << mv << ")\n";
            } else {
                cout << "Order book is empty.\n";
            }
        } else if (choice == 5) {
            int64_t lo, hi;
            cout << "Enter lowPrice and highPrice (ticks): ";
            cin >> lo >> hi;
            int64_t s1 = arr.rangeDepthQuery(lo, hi);
            int64_t s2 = avl.rangeDepthQuery(lo, hi);
            int64_t s3 = skip.rangeDepthQuery(lo, hi);
            cout << "Range Depth [" << lo << ", " << hi << "] -> SortedArray=" << s1
                 << ", AVLTree=" << s2 << ", SkipList=" << s3 << '\n';
        } else if (choice == 6) {
            vector<OrderRecord> sample = loadOrdersCsv(dataDir + "/sample_orders.csv");
            arr.clear(); avl.clear(); skip.clear();
            for (size_t i = 0; i < sample.size(); ++i) {
                arr.addOrder(sample[i].price, sample[i].qty);
                avl.addOrder(sample[i].price, sample[i].qty);
                skip.addOrder(sample[i].price, sample[i].qty);
            }
            cout << "Loaded " << sample.size() << " sample orders into all 3 structures.\n";
            printBookStats(arr, avl, skip);
        } else if (choice == 7) {
            printBookStats(arr, avl, skip);
        } else if (choice == 8) {
            arr.clear(); avl.clear(); skip.clear();
            cout << "All 3 order books cleared.\n";
        }
    }
}

static void runSinglePatternMenu(const string& dataDir) {
    cout << "\nSelect pattern:\n"
         << "1. uniform\n"
         << "2. ascending\n"
         << "3. descending\n"
         << "4. clustered\n"
         << "Choice: ";
    int pChoice = 1;
    cin >> pChoice;

    string pattern = "clustered";
    if (pChoice == 1) pattern = "uniform";
    else if (pChoice == 2) pattern = "ascending";
    else if (pChoice == 3) pattern = "descending";
    else pattern = "clustered";

    cout << "Enter N (e.g., 10000, 25000, 50000, 100000): ";
    size_t n = 10000;
    cin >> n;
    if (n == 0 || n > 100000) n = 100000;

    cout << '\n';
    printTableHeader();
    vector<BenchmarkResult> results = runSingleScenario(dataDir, pattern, n);
    for (size_t i = 0; i < results.size(); ++i) {
        printResultRow(results[i]);
    }
}

int main(int argc, char* argv[]) {
    const string dataDir  = "data";
    const string benchDir = "benchmarks";

    if (argc > 1 && string(argv[1]) == "--auto") {
        runFullBenchmarkSuite(dataDir, benchDir);
        return 0;
    }

    int choice = -1;
    while (choice != 0) {
        cout << "\n==========================================================\n"
             << "  Limit Order Book Price Level Index (209111 - DS Project)\n"
             << "  Sorted Array vs AVL Tree vs Skip List\n"
             << "==========================================================\n"
             << "1. Run Full Benchmark Suite (4 patterns x 10k-100k -> CSV)\n"
             << "2. Run Single Pattern & Size Benchmark\n"
             << "3. Interactive Live Order Book Demo (Viva Queries)\n"
             << "0. Exit\n"
             << "Choice: ";
        if (!(cin >> choice)) {
            cin.clear();
            cin.ignore(10000, '\n');
            continue;
        }

        if (choice == 1) {
            runFullBenchmarkSuite(dataDir, benchDir);
        } else if (choice == 2) {
            runSinglePatternMenu(dataDir);
        } else if (choice == 3) {
            interactiveVivaDemo(dataDir);
        }
    }

    cout << "Exiting.\n";
    return 0;
}
