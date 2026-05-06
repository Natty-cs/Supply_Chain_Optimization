# Supply Chain Optimization with Multistage DAG (C++)

![Language](https://img.shields.io/badge/Language-C%2B%2B17-blue) ![Status](https://img.shields.io/badge/Status-Complete-brightgreen) ![License](https://img.shields.io/badge/License-Academic-lightgrey)

---


## Overview
This project implements a **multistage directed acyclic graph (DAG)** model for supply chain optimization using **Backward Dynamic Programming (DP)**.

It is designed sfor academic use and includes:
- realistic sparse logistics network construction,
- route blocking and capacity constraints,
- multi-demand scenario analysis,
- correctness validation against a secondary DP method,
- edge-case experiments, scalability experiments, and runtime reporting.

---

## 🔧 System Requirements
- **Compiler:** C++17 or later (e.g., `g++`, `clang++`, MSVC with C++17 support)
- **Operating Systems:** Linux, macOS, Windows
- **Memory Requirement:** `< 256 MB RAM` for the current implementation and experiments
- **Dependencies:** Standard C++ libraries only (`iostream`, `iomanip`, `cstring`, `cstdio`, `chrono`)

---

## Problem Model
The supply chain is represented as a staged DAG:
- Stage 0: Global suppliers
- Stage 1: Regional suppliers
- Stage 2: Processing plants
- Stage 3: Distribution centers
- Stage 4: Retail clusters
- Stage 5: Final customers

Current stage sizes:
- `3, 12, 15, 10, 8, 2` (total `50` vertices)

Edges are allowed **only from stage `i` to stage `i+1`**.

---

## Dynamic Programming Formulation
For each vertex `v`:

`dp[v] = min(cost[v][u] + dp[u])` for all feasible `u` in the next stage.

Boundary condition:

`dp[destination] = 0`

This recurrence is solved backward from destination to source.

---

## Implemented Features
- **Array-based implementation** (academic requirement focused; no redesign to STL containers)
- **Sparse graph generation** with deterministic behavior
- **Constraint modeling**:
  - blocked routes,
  - capacity limits,
  - congestion-aware penalties
- **Enhanced cost model**:
  - distance component,
  - handling component,
  - congestion/delay component
- **Robustness checks**:
  - isolated node warnings,
  - infeasibility detection
- **Scenario analysis** for demand values:
  - `50`, `70`, `110`
- **Comparison summary table** (feasibility, cost, path length)
- **Bottleneck stage detection** (where constraints remove most edges)
- **Path-change detection** across demand scenarios
- **Validation module**:
  - compares Backward DP vs Forward DP result consistency
- **Edge-case testing mode**:
  - fully blocked network,
  - only backbone edges active,
  - fully dense stage connectivity
- **Scalability experiment**:
  - simulated sizes `V = 20, 50, 100`
  - reports edges evaluated and runtime
- **Memory estimate**:
  - adjacency matrix style vs adjacency list style

---

## Build and Run
From this folder:

```bash
g++ -std=c++17 -O2 supply_chain_multistage.cpp -o supply_chain_multistage
./supply_chain_multistage
```

---

## Output Structure
The program prints:
1. Per-demand scenario section (`=== Scenario: Demand = X ===`)
2. Graph/constraint statistics
3. DP recurrence demonstration with real numeric substitutions
4. Runtime per scenario
5. Validation result (Backward vs Forward DP)
6. Bottleneck stage
7. Optimal path and stage-wise cost contributions (if feasible)
8. Scenario comparison summary table
9. Interpretation insights
10. Formal DP equation section
11. Edge-case and scalability experiment outputs (if enabled)

---

## 📊 Sample Output
Below is representative output produced by the current implementation:

```text
=== Scenario: Demand = 50 ===
=== Multistage Supply Chain Graph Summary ===
Total stages  : 6
Total vertices: 50
Stage 0 -> vertices [0 ... 2] (count = 3)
Stage 1 -> vertices [3 ... 14] (count = 12)
Stage 2 -> vertices [15 ... 29] (count = 15)
Stage 3 -> vertices [30 ... 39] (count = 10)
Stage 4 -> vertices [40 ... 47] (count = 8)
Stage 5 -> vertices [48 ... 49] (count = 2)
```

```text
DP recurrence demonstration for vertex 0 (Source_GlobalSupplier_01):
  via u=4: cost[0→4] + cost[4] = 29 + 141 = 170
  ...
  Therefore cost[0] = min(...) = 170
```

```text
Minimum Supply Chain Cost: 170
Optimal Path (vertex indices): 0 → 4 → 17 → 32 → 43 → 49
Path length (number of hops): 5
Validation (Backward DP vs Forward DP): MATCH (cost = 170)
```

---

## Results Tables

### ✅ Demand Scenario Comparison
| Demand | Feasible | Cost | Path Length |
|---:|:---:|---:|---:|
| 50  | Yes | 170 | 5 |
| 70  | Yes | 179 | 5 |
| 110 | No  | -   | - |

### 📈 Scalability Results
| V | Edges Evaluated | Runtime (μs) |
|---:|---:|---:|
| 20  | 57  | 0 |
| 50  | 263 | 3 |
| 100 | 861 | 9 |

### 🧪 Edge Case Test Results
| Test Case | Result | Cost |
|---|---|---:|
| Fully blocked network | Infeasible | - |
| Only backbone edges active | Feasible | 155 |
| Fully dense connectivity | Feasible | 127 |

---

## Experiment Toggle Flags
In the source code, you can enable/disable modules using:
- `RUN_VALIDATION`
- `RUN_STRESS_TEST`
- `RUN_SCALABILITY_TEST`

Set each to `true` or `false` depending on the report scope needed.

---

## Complexity Notes
- **Adjacency matrix perspective**:
  - time (dense scan style): `O(V^2)`
  - space: `O(V^2)`
- **Adjacency list perspective** (conceptual comparison):
  - time: `O(V + E)`
  - space: `O(V + E)`

---

## 🔍 Key Findings
- **Correctness validation:** Backward DP and Forward DP results match across tested demand scenarios (including infeasibility at high demand).
- **Demand sensitivity:** Increasing demand from `50` to `70` raises route cost; demand `110` makes the system infeasible.
- **Bottleneck identification:** The most constrained transition is typically around **Stage 1 -> 2** in aggregated scenario analysis.
- **Scalability observation:** As `V` increases (`20 -> 50 -> 100`), both evaluated edges and runtime increase in expected fashion.
- **Memory efficiency:** Sparse adjacency-list representation is much more memory efficient than matrix-style representation for sparse networks.

---

## 💾 Memory Usage Comparison
Representative estimates from the current run:

| Representation | Approximate Memory |
|---|---:|
| Adjacency-matrix style (cost + attribute arrays) | ~52,500 bytes |
| Adjacency-list style (sparse approximation) | ~3,264 bytes |

---

## License
This project is provided for **academic and educational use only**.  
Reuse is permitted for coursework, research prototypes, and learning with proper attribution.

---

## Academic Use Notes
This implementation is intended as a complete academic prototype:
- deterministic and reproducible,
- clearly commented,
- includes both computational and analytical outputs,
- suitable for assignment/report submission with experiment evidence.

