#pragma once

#include "common.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

// Auxiliary CSV loaders for dataset ingestion.
// (Standard std::vector is allowed here strictly for I/O parsing, not in core DS logic.)

inline vector<OrderRecord> loadOrdersCsv(const string& path, size_t maxRows = 0) {
    vector<OrderRecord> orders;
    ifstream in(path);
    if (!in.is_open()) {
        cerr << "Error: cannot open orders file: " << path << '\n';
        return orders;
    }

    if (maxRows > 0) {
        orders.reserve(maxRows);
    }

    string line;
    if (!getline(in, line)) {
        return orders; // Empty file (skip header)
    }

    while (getline(in, line)) {
        if (line.empty()) continue;
        stringstream ss(line);
        string idStr, priceStr, qtyStr;
        if (!getline(ss, idStr, ',') || !getline(ss, priceStr, ',') || !getline(ss, qtyStr, ',')) {
            continue;
        }
        OrderRecord rec;
        rec.orderId = stoll(idStr);
        rec.price = stoll(priceStr);
        rec.qty = stoll(qtyStr);
        orders.push_back(rec);

        if (maxRows > 0 && orders.size() >= maxRows) {
            break;
        }
    }
    return orders;
}

inline vector<Operation> loadOpsCsv(const string& path) {
    vector<Operation> ops;
    ifstream in(path);
    if (!in.is_open()) {
        cerr << "Error: cannot open ops file: " << path << '\n';
        return ops;
    }

    string line;
    if (!getline(in, line)) {
        return ops; // Skip header
    }

    while (getline(in, line)) {
        if (line.empty()) continue;
        stringstream ss(line);
        string typeStr, priceStr, qtyStr, highStr;
        if (!getline(ss, typeStr, ',') || !getline(ss, priceStr, ',') ||
            !getline(ss, qtyStr, ',') || !getline(ss, highStr, ',')) {
            continue;
        }

        Operation op;
        if (typeStr == "ADD") op.type = OP_ADD;
        else if (typeStr == "CANCEL") op.type = OP_CANCEL;
        else if (typeStr == "LOOKUP") op.type = OP_LOOKUP;
        else if (typeStr == "RANGE") op.type = OP_RANGE;
        else continue;

        op.price = stoll(priceStr);
        op.qty = stoll(qtyStr);
        op.highPrice = stoll(highStr);
        ops.push_back(op);
    }
    return ops;
}
