#pragma once

#include "avl_tree_index.h"
#include "common.h"
#include "dataset_io.h"
#include "skip_list_index.h"
#include "sorted_array_index.h"
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

using namespace std;

struct BenchmarkResult {
    string pattern;
    size_t n;
    string dsName;
    size_t uniqueLevelsAfterLoad;
    size_t finalLevels;
    double loadMs;
    double addOpsMs;
    double cancelOpsMs;
    double lookupOpsMs;
    double rangeOpsMs;
    double bestPrice10kMs;
    double mixed20kMs;
    double peakMemoryMB;
    int64_t checksum;
};

// Volatile sink prevents compiler optimization from discarding query results.
static volatile int64_t g_benchSink = 0;

inline double elapsedMs(chrono::steady_clock::time_point start,
                        chrono::steady_clock::time_point end) {
    return chrono::duration<double, milli>(end - start).count();
}

inline void loadAllOrders(IOrderBookIndex& book, const vector<OrderRecord>& orders) {
    book.clear();
    for (size_t i = 0; i < orders.size(); ++i) {
        book.addOrder(orders[i].price, orders[i].qty);
    }
}

inline BenchmarkResult benchmarkOne(IOrderBookIndex& book,
                                    const string& pattern,
                                    const vector<OrderRecord>& orders,
                                    const vector<Operation>& ops) {
    BenchmarkResult res;
    res.pattern = pattern;
    res.n = orders.size();
    res.dsName = book.name();

    // Separate op slices for isolated per-operation timing (without clock overhead inside loops).
    vector<Operation> addOps, cancelOps, lookupOps, rangeOps;
    for (size_t i = 0; i < ops.size(); ++i) {
        switch (ops[i].type) {
            case OP_ADD:    addOps.push_back(ops[i]); break;
            case OP_CANCEL: cancelOps.push_back(ops[i]); break;
            case OP_LOOKUP: lookupOps.push_back(ops[i]); break;
            case OP_RANGE:  rangeOps.push_back(ops[i]); break;
        }
    }

    size_t peakBytes = 0;
    auto updatePeak = [&]() {
        size_t cur = book.memoryUsageBytes();
        if (cur > peakBytes) peakBytes = cur;
    };

    // 1. Load phase (N orders)
    book.clear();
    auto t0 = chrono::steady_clock::now();
    for (size_t i = 0; i < orders.size(); ++i) {
        book.addOrder(orders[i].price, orders[i].qty);
    }
    auto t1 = chrono::steady_clock::now();
    res.loadMs = elapsedMs(t0, t1);
    res.uniqueLevelsAfterLoad = book.levelCount();
    updatePeak();

    // 2. Best/Max Price query benchmark (10,000 iterations)
    int64_t bp = 0, bv = 0, mp = 0, mv = 0;
    int64_t sink = 0;
    t0 = chrono::steady_clock::now();
    for (int i = 0; i < 10000; ++i) {
        if (book.getBestPrice(bp, bv)) sink += bp;
        if (book.getMaxPrice(mp, mv)) sink += mp;
    }
    t1 = chrono::steady_clock::now();
    res.bestPrice10kMs = elapsedMs(t0, t1);

    // 3. Isolated LOOKUP ops (read-only on loaded book)
    int64_t lv = 0;
    int32_t lc = 0;
    t0 = chrono::steady_clock::now();
    for (size_t i = 0; i < lookupOps.size(); ++i) {
        if (book.lookupPrice(lookupOps[i].price, lv, lc)) sink += lv;
    }
    t1 = chrono::steady_clock::now();
    res.lookupOpsMs = elapsedMs(t0, t1);

    // 4. Isolated RANGE depth ops (read-only on loaded book)
    t0 = chrono::steady_clock::now();
    for (size_t i = 0; i < rangeOps.size(); ++i) {
        sink += book.rangeDepthQuery(rangeOps[i].price, rangeOps[i].highPrice);
    }
    t1 = chrono::steady_clock::now();
    res.rangeOpsMs = elapsedMs(t0, t1);

    // 5. Isolated ADD ops on freshly loaded book
    loadAllOrders(book, orders);
    t0 = chrono::steady_clock::now();
    for (size_t i = 0; i < addOps.size(); ++i) {
        book.addOrder(addOps[i].price, addOps[i].qty);
    }
    t1 = chrono::steady_clock::now();
    res.addOpsMs = elapsedMs(t0, t1);
    updatePeak();

    // 6. Isolated CANCEL ops on freshly loaded book
    loadAllOrders(book, orders);
    t0 = chrono::steady_clock::now();
    for (size_t i = 0; i < cancelOps.size(); ++i) {
        if (book.cancelOrder(cancelOps[i].price, cancelOps[i].qty)) sink += 1;
    }
    t1 = chrono::steady_clock::now();
    res.cancelOpsMs = elapsedMs(t0, t1);

    // 7. Full 20,000 mixed workload (ADD / CANCEL / LOOKUP / RANGE) on freshly loaded book
    loadAllOrders(book, orders);
    int64_t mixedChecksum = 0;
    t0 = chrono::steady_clock::now();
    for (size_t i = 0; i < ops.size(); ++i) {
        const Operation& op = ops[i];
        switch (op.type) {
            case OP_ADD:
                book.addOrder(op.price, op.qty);
                break;
            case OP_CANCEL:
                if (book.cancelOrder(op.price, op.qty)) mixedChecksum += 1;
                break;
            case OP_LOOKUP:
                if (book.lookupPrice(op.price, lv, lc)) mixedChecksum += (lv + lc);
                break;
            case OP_RANGE:
                mixedChecksum += book.rangeDepthQuery(op.price, op.highPrice);
                break;
        }
    }
    t1 = chrono::steady_clock::now();
    res.mixed20kMs = elapsedMs(t0, t1);
    res.finalLevels = book.levelCount();
    updatePeak();

    if (book.getBestPrice(bp, bv)) mixedChecksum += bp + bv;
    if (book.getMaxPrice(mp, mv)) mixedChecksum += mp + mv;
    res.checksum = mixedChecksum;
    g_benchSink += sink + mixedChecksum;

    res.peakMemoryMB = static_cast<double>(peakBytes) / (1024.0 * 1024.0);
    return res;
}

inline void printResultRow(const BenchmarkResult& r) {
    cout << left << setw(11) << r.pattern
         << right << setw(7) << r.n
         << "  " << left << setw(12) << r.dsName
         << right << setw(8) << r.uniqueLevelsAfterLoad
         << fixed << setprecision(2)
         << setw(9) << r.loadMs
         << setw(9) << r.addOpsMs
         << setw(9) << r.cancelOpsMs
         << setw(9) << r.lookupOpsMs
         << setw(9) << r.rangeOpsMs
         << setw(9) << r.bestPrice10kMs
         << setw(10) << r.mixed20kMs
         << setprecision(3)
         << setw(9) << r.peakMemoryMB << '\n';
}

inline void printTableHeader() {
    cout << left << setw(11) << "Pattern"
         << right << setw(7) << "N"
         << "  " << left << setw(12) << "Structure"
         << right << setw(8) << "Levels"
         << setw(9) << "Load(ms)"
         << setw(9) << "Add(ms)"
         << setw(9) << "Cnl(ms)"
         << setw(9) << "Lkp(ms)"
         << setw(9) << "Rng(ms)"
         << setw(9) << "Bst(ms)"
         << setw(10) << "Mix20k"
         << setw(9) << "Mem(MB)" << '\n';
    cout << string(111, '-') << '\n';
}

inline void exportResultsCsv(const string& path, const vector<BenchmarkResult>& results) {
    ofstream out(path);
    if (!out.is_open()) {
        cerr << "Error: cannot write CSV to " << path << '\n';
        return;
    }

    out << "pattern,N,structure,unique_levels_load,final_levels,load_ms,add_ops_ms,"
        << "cancel_ops_ms,lookup_ops_ms,range_ops_ms,best_price_10k_ms,mixed_20k_ms,"
        << "peak_memory_mb\n";

    out << fixed << setprecision(4);
    for (size_t i = 0; i < results.size(); ++i) {
        const BenchmarkResult& r = results[i];
        out << r.pattern << ','
            << r.n << ','
            << r.dsName << ','
            << r.uniqueLevelsAfterLoad << ','
            << r.finalLevels << ','
            << r.loadMs << ','
            << r.addOpsMs << ','
            << r.cancelOpsMs << ','
            << r.lookupOpsMs << ','
            << r.rangeOpsMs << ','
            << r.bestPrice10kMs << ','
            << r.mixed20kMs << ','
            << r.peakMemoryMB << '\n';
    }
    cout << "Saved CSV: " << path << '\n';
}

inline vector<BenchmarkResult> runSingleScenario(const string& dataDir,
                                                 const string& pattern,
                                                 size_t n) {
    string ordersPath = dataDir + "/orders_" + pattern + "_100k.csv";
    string opsPath    = dataDir + "/ops_20k_" + pattern + ".csv";

    vector<OrderRecord> orders = loadOrdersCsv(ordersPath, n);
    vector<Operation> ops = loadOpsCsv(opsPath);

    vector<BenchmarkResult> out;
    if (orders.empty() || ops.empty()) {
        cerr << "Error: missing dataset files for pattern=" << pattern << '\n';
        return out;
    }

    SortedArrayIndex arr;
    AVLTreeIndex avl;
    SkipListIndex skip;

    BenchmarkResult rArr  = benchmarkOne(arr,  pattern, orders, ops);
    BenchmarkResult rAvl  = benchmarkOne(avl,  pattern, orders, ops);
    BenchmarkResult rSkip = benchmarkOne(skip, pattern, orders, ops);

    if (rArr.checksum != rAvl.checksum || rAvl.checksum != rSkip.checksum ||
        rArr.finalLevels != rAvl.finalLevels || rAvl.finalLevels != rSkip.finalLevels) {
        cerr << "PARITY MISMATCH detected for pattern=" << pattern << " N=" << n << "!\n";
    }

    out.push_back(rArr);
    out.push_back(rAvl);
    out.push_back(rSkip);
    return out;
}

inline void runFullBenchmarkSuite(const string& dataDir, const string& benchDir) {
    const vector<string> patterns = {"uniform", "ascending", "descending", "clustered"};
    const vector<size_t> sizes    = {10000, 25000, 50000, 100000};

    vector<BenchmarkResult> allResults;
    vector<BenchmarkResult> summary100k;

    cout << "\n=== FULL LIMIT ORDER BOOK BENCHMARK SUITE (4 Patterns x 4 Sizes x 3 Structures) ===\n\n";
    printTableHeader();

    for (size_t p = 0; p < patterns.size(); ++p) {
        for (size_t s = 0; s < sizes.size(); ++s) {
            vector<BenchmarkResult> batch = runSingleScenario(dataDir, patterns[p], sizes[s]);
            for (size_t i = 0; i < batch.size(); ++i) {
                printResultRow(batch[i]);
                allResults.push_back(batch[i]);
                if (sizes[s] == 100000) {
                    summary100k.push_back(batch[i]);
                }
            }
        }
        cout << string(111, '-') << '\n';
    }

    exportResultsCsv(benchDir + "/benchmark_results.csv", allResults);
    exportResultsCsv(benchDir + "/summary_100k.csv", summary100k);
    cout << "Parity check completed across all " << allResults.size() / 3
         << " (pattern, N) scenarios.\n";
}
