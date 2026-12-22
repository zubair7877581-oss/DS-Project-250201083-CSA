#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <vector>

using namespace std;

struct OrderRecord {
    int64_t orderId;
    int64_t price;
    int64_t qty;
};

static const int NUM_ORDERS = 100000;
static const int NUM_OPS    = 20000;
static const int SAMPLE_LEN = 100;
static const uint32_t SEED  = 42;

static int64_t clampVal(int64_t v, int64_t lo, int64_t hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static vector<OrderRecord> generateOrders(const string& pattern, mt19937& rng,
                                          int64_t& minPrice, int64_t& maxPrice) {
    vector<OrderRecord> orders;
    orders.reserve(NUM_ORDERS);

    uniform_int_distribution<int64_t> qtyDist(1, 500);

    if (pattern == "uniform") {
        uniform_int_distribution<int64_t> priceDist(50000, 550000);
        minPrice = 50000;
        maxPrice = 550000;
        for (int i = 1; i <= NUM_ORDERS; ++i) {
            orders.push_back({i, priceDist(rng), qtyDist(rng)});
        }
    } else if (pattern == "ascending") {
        uniform_int_distribution<int> dupRoll(1, 100);
        uniform_int_distribution<int64_t> stepDist(1, 3);
        int64_t p = 50000;
        minPrice = p;
        for (int i = 1; i <= NUM_ORDERS; ++i) {
            if (i > 1 && dupRoll(rng) > 15) {
                p += stepDist(rng);
            }
            orders.push_back({i, p, qtyDist(rng)});
        }
        maxPrice = p;
    } else if (pattern == "descending") {
        uniform_int_distribution<int> dupRoll(1, 100);
        uniform_int_distribution<int64_t> stepDist(1, 3);
        int64_t p = 300000;
        maxPrice = p;
        for (int i = 1; i <= NUM_ORDERS; ++i) {
            if (i > 1 && dupRoll(rng) > 15) {
                p -= stepDist(rng);
            }
            orders.push_back({i, p, qtyDist(rng)});
        }
        minPrice = p;
    } else if (pattern == "clustered") {
        normal_distribution<double> normDist(100000.0, 500.0);
        minPrice = 50000;
        maxPrice = 150000;
        for (int i = 1; i <= NUM_ORDERS; ++i) {
            int64_t p = static_cast<int64_t>(llround(normDist(rng)));
            p = clampVal(p, minPrice, maxPrice);
            orders.push_back({i, p, qtyDist(rng)});
        }
    }

    return orders;
}

static void writeOrdersCsv(const string& path, const vector<OrderRecord>& orders, size_t count) {
    ofstream out(path);
    if (!out.is_open()) {
        cerr << "Error: cannot open " << path << " for writing\n";
        exit(1);
    }
    out << "order_id,price,qty\n";
    for (size_t i = 0; i < count && i < orders.size(); ++i) {
        out << orders[i].orderId << ',' << orders[i].price << ',' << orders[i].qty << '\n';
    }
}

static void writeOpsCsv(const string& path, const string& pattern,
                        const vector<OrderRecord>& orders,
                        int64_t minPrice, int64_t maxPrice, mt19937& rng) {
    ofstream out(path);
    if (!out.is_open()) {
        cerr << "Error: cannot open " << path << " for writing\n";
        exit(1);
    }

    out << "op_type,price,qty,high_price\n";

    uniform_int_distribution<int> opRoll(1, 100);
    uniform_int_distribution<int> pctRoll(1, 100);
    uniform_int_distribution<size_t> idxDist(0, orders.size() - 1);
    uniform_int_distribution<int64_t> qtyDist(1, 500);
    uniform_int_distribution<int64_t> fullPriceDist(minPrice, maxPrice);
    normal_distribution<double> clusterDist(100000.0, 500.0);

    int64_t maxRangeWidth = (pattern == "clustered") ? 2000 : 20000;
    int64_t minRangeWidth = (pattern == "clustered") ? 100  : 500;
    uniform_int_distribution<int64_t> widthDist(minRangeWidth, maxRangeWidth);

    int addCount = 0, cancelCount = 0, lookupCount = 0, rangeCount = 0;

    for (int i = 0; i < NUM_OPS; ++i) {
        int r = opRoll(rng);
        if (r <= 40) {
            // 40% ADD
            int64_t p = (pattern == "clustered")
                            ? clampVal(static_cast<int64_t>(llround(clusterDist(rng))), minPrice, maxPrice)
                            : fullPriceDist(rng);
            int64_t q = qtyDist(rng);
            out << "ADD," << p << ',' << q << ",0\n";
            ++addCount;
        } else if (r <= 65) {
            // 25% CANCEL (90% from existing orders, 10% miss edge case)
            if (pctRoll(rng) <= 90) {
                const OrderRecord& ord = orders[idxDist(rng)];
                int64_t cancelQty = (pctRoll(rng) <= 50) ? ord.qty : max<int64_t>(1, ord.qty / 2);
                out << "CANCEL," << ord.price << ',' << cancelQty << ",0\n";
            } else {
                // Intentionally outside active range or rare miss
                int64_t missPrice = maxPrice + 1000 + (i % 500);
                out << "CANCEL," << missPrice << ",10,0\n";
            }
            ++cancelCount;
        } else if (r <= 90) {
            // 25% LOOKUP (70% existing hit, 30% random/miss)
            if (pctRoll(rng) <= 70) {
                const OrderRecord& ord = orders[idxDist(rng)];
                out << "LOOKUP," << ord.price << ",0,0\n";
            } else {
                int64_t p = (pctRoll(rng) <= 50) ? (maxPrice + 500 + (i % 1000)) : fullPriceDist(rng);
                out << "LOOKUP," << p << ",0,0\n";
            }
            ++lookupCount;
        } else {
            // 10% RANGE [low, high]
            int64_t lo = (pattern == "clustered")
                             ? clampVal(static_cast<int64_t>(llround(clusterDist(rng))), minPrice, maxPrice)
                             : fullPriceDist(rng);
            int64_t hi = min(maxPrice, lo + widthDist(rng));
            if (hi < lo) swap(lo, hi);
            out << "RANGE," << lo << ",0," << hi << '\n';
            ++rangeCount;
        }
    }

    cout << "  Ops -> ADD: " << addCount << ", CANCEL: " << cancelCount
         << ", LOOKUP: " << lookupCount << ", RANGE: " << rangeCount << '\n';
}

static size_t countUniquePrices(vector<OrderRecord> orders) {
    sort(orders.begin(), orders.end(), [](const OrderRecord& a, const OrderRecord& b) {
        return a.price < b.price;
    });
    size_t uniqueCount = 0;
    for (size_t i = 0; i < orders.size(); ++i) {
        if (i == 0 || orders[i].price != orders[i - 1].price) {
            ++uniqueCount;
        }
    }
    return uniqueCount;
}

int main() {
    const vector<string> patterns = {"uniform", "ascending", "descending", "clustered"};

    for (size_t idx = 0; idx < patterns.size(); ++idx) {
        const string& pat = patterns[idx];
        mt19937 rng(SEED + static_cast<uint32_t>(idx * 100));

        int64_t minPrice = 0, maxPrice = 0;
        vector<OrderRecord> orders = generateOrders(pat, rng, minPrice, maxPrice);

        string ordersPath = "data/orders_" + pat + "_100k.csv";
        string opsPath    = "data/ops_20k_" + pat + ".csv";

        writeOrdersCsv(ordersPath, orders, orders.size());
        cout << "Generated " << ordersPath << " (rows=" << orders.size()
             << ", range=[" << minPrice << ", " << maxPrice << "]"
             << ", uniquePrices=" << countUniquePrices(orders) << ")\n";

        writeOpsCsv(opsPath, pat, orders, minPrice, maxPrice, rng);

        if (pat == "clustered") {
            writeOrdersCsv("data/sample_orders.csv", orders, SAMPLE_LEN);
            cout << "Generated data/sample_orders.csv (rows=" << SAMPLE_LEN << ")\n";
        }
    }

    return 0;
}
