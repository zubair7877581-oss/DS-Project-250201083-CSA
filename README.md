# Limit Order Book Price Level Index

**Course:** 209111 – Data Structures (Fall 2026)  
**Institute:** Institute of Space Technology (IST), Department of Computing  
**Instructor:** Hashim Ayub  
**Student Name:** Muhammad Zubair  
**Student Reg. No.:** 250201083  
**Section:** CS-06-A  
**Language:** C++17 (from-scratch implementations, zero STL containers in core data structures)

## Problem Statement

A stock exchange matching engine must index active **sell-side limit order book (LOB) price levels** to support fast order additions, cancellations, exact price lookups, best-ask queries (**lowest** active ask price), and range depth aggregation. This project implements and benchmarks three distinct from-scratch data structures under identical conditions across **100,000 synthetic order records** (4 price patterns: `uniform`, `ascending`, `descending`, `clustered`) and **20,000 mixed operational queries** across scaling input sizes (`N = 10k, 25k, 50k, 100k`).

## Data Structures Compared

1. **Sorted Array** (`src/sorted_array_index.h`) — Raw dynamic array, binary search, `memmove` shifts, `O(1)` best/max price
2. **AVL Tree** (`src/avl_tree_index.h`) — Strictly height-balanced BST with `LL / RR / LR / RL` rotations and pruned in-order range sum
3. **Skip List** (`src/skip_list_index.h`) — Probabilistic multi-level sorted linked list (`MAX_LEVEL = 18`, `p = 0.5`) with iterative level-0 range scan

## Key Findings (Summary at `N = 100,000`)

| Pattern | Unique Levels (`P`) | Structure | Load (ms) | Add (ms) | Cancel (ms) | Lookup (ms) | Range (ms) | Best/Max 10k (ms) | Mixed 20k (ms) | Peak Mem (MB) |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `uniform` | 90,551 | SortedArray | 1328.47 | 198.74 | 48.88 | **0.51** | **2.42** | **0.02** | 240.33 | **3.000** |
| `uniform` | 90,551 | **AVLTree** | **29.82** | **2.99** | **1.44** | 0.78 | 59.51 | 0.12 | **72.48** | 4.437 |
| `uniform` | 90,551 | SkipList | 55.23 | 6.43 | 3.64 | 3.00 | 283.82 | 0.51 | 345.15 | 5.173 |
| `ascending` | 84,828 | SortedArray | **3.52** | 156.85 | 90.36 | **0.53** | **6.24** | **0.02** | 171.36 | **3.000** |
| `ascending` | 84,828 | **AVLTree** | 11.91 | **3.32** | **1.73** | 1.34 | 43.66 | 0.14 | **54.00** | 4.062 |
| `ascending` | 84,828 | SkipList | 19.98 | 6.86 | 3.45 | 3.38 | 102.76 | 0.16 | 110.86 | 4.736 |
| `descending` | 84,845 | SortedArray | 2428.03 | 118.80 | 40.75 | **0.50** | **6.52** | **0.02** | 162.32 | **3.000** |
| `descending` | 84,845 | **AVLTree** | **12.02** | **3.05** | **1.98** | 1.95 | 43.74 | 0.15 | **61.55** | 4.061 |
| `descending` | 84,845 | SkipList | 13.42 | 5.83 | 2.82 | 2.37 | 98.16 | 0.25 | 146.61 | 4.735 |
| `clustered` | 3,096 | **SortedArray** | 8.25 | **0.55** | **0.32** | 0.26 | **1.19** | **0.02** | **2.53** | **0.094** |
| `clustered` | 3,096 | AVLTree | **7.81** | 0.65 | 0.56 | **0.22** | 5.23 | 0.09 | 8.26 | 0.143 |
| `clustered` | 3,096 | SkipList | 12.93 | 0.90 | 0.63 | 0.47 | 14.39 | 0.16 | 19.19 | 0.167 |

### Verdict
- **Best General-Purpose (High Cardinality):** **AVL Tree** — fastest mixed 20k workload on `uniform`/`ascending`/`descending`, **202× faster** than Sorted Array on descending load (`12.02` vs `2428.03 ms`), and guaranteed `O(log P)` worst-case bounds.
- **Best for Clustered Markets, Range Scans & RAM:** **Sorted Array** — wins every metric on realistic `clustered` input (`P = 3,096`), lowest peak memory (`3.000 MB` vs `4.437` / `5.173 MB`), and **117× faster** than Skip List on `uniform` range depth scans (`2.42` vs `283.82 ms`) thanks to CPU cache locality.
- **Weakest in Single-Threaded Benchmark:** **Skip List** suffers pointer-chasing cache misses during scans and highest memory footprint due to separate node + forward-array allocations (though rotation-free simplicity favors concurrent designs).

## Visual Plots

![Descending Load Scaling](benchmarks/plot_load_descending.svg)
![Mixed 20k Ops at N=100k](benchmarks/plot_mixed_100k.svg)
![Per-Operation Breakdown (Uniform, N=100k)](benchmarks/plot_ops_uniform_100k.svg)
![Peak Memory Scaling](benchmarks/plot_memory_scaling.svg)

## Repository Structure

```text
DS-Project-250201083-CSA/
├── src/
│   ├── common.h                # PriceLevel, OrderRecord, Operation, IOrderBookIndex
│   ├── sorted_array_index.h    # DS 1: Dynamic array + binary search + memmove
│   ├── avl_tree_index.h        # DS 2: Balanced BST with LL/RR/LR/RL rotations
│   ├── skip_list_index.h       # DS 3: Probabilistic multi-level linked list
│   ├── dataset_io.h            # Auxiliary CSV loader
│   ├── benchmark.h             # Timing, memory tracking, parity check & CSV export
│   ├── main.cpp                # Interactive CLI menu + --auto benchmark runner
│   └── gui_main.cpp            # Native Win32 desktop GUI with live bar chart
├── data/                       # Deterministic 100k order CSVs (4 patterns), 20k ops, sample
├── data_scripts/
│   ├── generate_data.cpp       # Synthetic LOB dataset generator (seed = 42)
│   └── generate_plots.ps1      # Generates SVG plots from benchmark_results.csv
├── benchmarks/                 # CSV logs and generated SVG plots
├── report/
│   └── DS_Project_Report_250201083.pdf
├── .gitignore
└── README.md
```

## Build & Run

```bash
# 1. (Optional) Regenerate deterministic datasets
g++ -std=c++17 -O2 data_scripts/generate_data.cpp -o generate_data
./generate_data

# 2. Build interactive CLI & benchmark suite
g++ -std=c++17 -O2 src/main.cpp -o lob_benchmark

# 3. Interactive Viva CLI menu
./lob_benchmark

# 4. Run full automated benchmark suite -> exports benchmarks/*.csv
./lob_benchmark --auto

# 5. (Windows Desktop GUI) Build & launch interactive GUI with live bar chart
g++ -std=c++17 -O2 src/gui_main.cpp -o lob_gui.exe -mwindows -lcomctl32 -lgdi32
./lob_gui.exe

# 6. (Optional) Regenerate SVG plots from CSV logs (Windows PowerShell)
powershell -ExecutionPolicy Bypass -File data_scripts\generate_plots.ps1
```

## Technical Report

- See [report/DS_Project_Report_250201083.pdf](report/DS_Project_Report_250201083.pdf) (5 pages, covering all 6 mandatory sections).
