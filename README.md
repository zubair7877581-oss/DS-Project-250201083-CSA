# Limit Order Book Price Level Index

**Course:** 209111 – Data Structures (Fall 2026)  
**Institute:** Institute of Space Technology (IST), Department of Computing  
**Student Name:** Muhammad Zubair  
**Student Reg. No.:** 250201083  
**Section:** CSA  
**Language:** C++ (from-scratch implementations)

## Problem Statement

A stock exchange matching engine must index active **limit order book price levels** to support fast order insertions, cancellations, exact price lookups, best-price queries, and range depth aggregation. This project implements and benchmarks three distinct from-scratch data structures under identical conditions across **100,000 synthetic order records** (4 price distribution patterns) and **20,000 mixed operational queries** across scaling input sizes (`N = 10k, 25k, 50k, 100k`).

## Data Structures Compared

1. **Sorted Array** (binary search + `memmove`)
2. **AVL Tree** (strictly height-balanced BST)
3. **Skip List** (probabilistic multi-level sorted linked list)

## Key Operations Benchmarked

- **Add Order** (insert new price level or aggregate volume at existing level)
- **Cancel Order** (reduce volume / delete empty price level)
- **Price Lookup** (exact price level volume and order count)
- **Best Price Query** (sell-side best ask = lowest price; highest price also reported)
- **Range Depth Query** (total volume across `[lowPrice, highPrice]`)

## Metrics

- Execution Time (`ms`)
- Peak / Allocated Memory (`MB`)
- Scalability across `N = 10k, 25k, 50k, 100k`

## Repository Structure

```text
DS-Project-250201083-CSA/
├── src/            # C++ source files (common interface, 3 data structures, harness, CLI)
├── data_scripts/   # Synthetic dataset generator and benchmark plotting scripts
├── benchmarks/     # Exported CSV timing/memory logs and plots
├── report/         # Technical report (PDF, 1-5 pages)
├── .gitignore
└── README.md
```

## Build & Run (Planned)

```bash
g++ -std=c++17 -O2 src/*.cpp -o lob_benchmark
./lob_benchmark
```

## Benchmark Summary

*To be populated after completing implementation and running benchmarks across `N = 10k, 25k, 50k, 100k`.*

| Data Structure | Avg Add (ms) | Avg Cancel (ms) | Avg Lookup (ms) | Range Depth (ms) | Peak Memory (MB) |
|---|---:|---:|---:|---:|---:|
| Sorted Array | TBD | TBD | TBD | TBD | TBD |
| AVL Tree | TBD | TBD | TBD | TBD | TBD |
| Skip List | TBD | TBD | TBD | TBD | TBD |
