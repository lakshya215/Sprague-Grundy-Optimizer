# High-Performance Sprague-Grundy Game Theory Solver

A ultra-low-latency, zero-allocation C++20 engine designed to compute Sprague-Grundy (nim-value) states and optimal moves for impartial games. Built specifically with systems engineering and quantitative finance performance paradigms in mind, this solver eliminates virtual function overhead, minimizes pointer chasing, and guarantees zero dynamic heap allocations during depth-first search (DFS) traversals.

---

## Technical Highlights

*   **Compile-Time Monomorphization**: Utilizes **C++20 Concepts** to enforce static game definitions. All state transitions, hashing, and move-generation compile directly into inlined static calls, bypassing the `vtable` indirection and pointer overhead associated with traditional runtime interfaces.
*   **Zero-Allocation DFS**: Custom stack-allocated `StaticVector` manages transition state vectors on the stack, eliminating dynamic heap allocations during recursive DAG traversals.
*   **Amortized $O(1)$ Reset-Free MEX**: Replaces standard boolean or bitset arrays for Minimum Excluded (MEX) calculations with an **Epoch Array**. Instead of clearing the array on every step (which incurs $O(N)$ overhead), it increments a global epoch counter to reuse the buffer in $O(\text{transitions})$ time.
*   **Custom Cache Architectures**: Designed to replace standard associative containers (`std::unordered_map`) which suffer from node allocation overhead and cache thrashing:
    *   **`DirectVectorCache`**: Contiguous direct array mapping providing $O(1)$ indexing and maximum L1/L2 cache locality for dense state spaces.
    *   **`FlatHashMapCache`**: A custom open-addressing hash map utilizing linear probing and power-of-two capacity sizing, preventing pointer-chasing and ensuring cache-line friendliness for sparse DAG games.

---

## Architectural Deep-Dive

### C++20 Concepts Interface

Impartial games are validated at compile-time using the following constraints defined in `game_concept.hpp`:

```cpp
template<typename T>
concept Hashable = requires(T a) {
    { std::hash<T>{}(a) } -> std::convertible_to<std::size_t>;
};

template<typename S>
concept GameState = std::equality_comparable<S> && Hashable<S>;

template<typename G, typename S>
concept ImpartialGame = GameState<S> && requires(G game, const S& state) {
    { game.get_valid_moves(state) } -> std::ranges::input_range;
    requires std::convertible_to<std::ranges::range_value_t<decltype(game.get_valid_moves(state))>, S>;
};
```

This enforces that any custom game class defines a state type `S` and a transition function `get_valid_moves(state)`. Since it utilizes compile-time constraints, the compiler can perform aggressive loop unrolling, dead-code elimination, and interprocedural optimizations (IPO/LTO) across the game logic and solver engine.

### Memory & Caching Architecture

Standard dynamic programming solvers rely on `std::unordered_map`. For performance-critical systems, this is a bottleneck due to:
1.  **Node Allocations**: Every insertion allocates a new linked list node on the heap.
2.  **Pointer Chasing**: Traversing bucketing chains triggers CPU cache misses.

This repository provides three template-configurable caching policies:

| Cache Policy | Lookups | Allocation Complexity | Optimal Workload |
| :--- | :--- | :--- | :--- |
| `UnorderedMapCache` | $O(1)$ average | $O(\text{States})$ dynamic allocations | Baseline reference |
| `FlatHashMapCache` | $O(1)$ cache-friendly | $O(1)$ table resize allocation | Sparse DAGs / non-contiguous states |
| `DirectVectorCache` | $O(1)$ array offset | $O(1)$ initial vector resize | Dense state spaces (e.g. subtraction, Nim) |

---

## Benchmarking & Performance Results

### Heap Allocation Tracking

To guarantee that the DFS traversal is completely allocation-free, the benchmarking suite overloads the global `operator new` and `operator delete` to track heap allocation counters during execution:

```cpp
std::atomic<size_t> g_allocation_count{0};

void* operator new(std::size_t size) {
    g_allocation_count.fetch_add(1, std::memory_order_relaxed);
    void* p = std::malloc(size);
    if (!p) throw std::bad_alloc();
    return p;
}
```

Google Benchmark outputs show the allocation count per run. Once the cache policies pre-allocate their capacity, the **Optimized FlatHashMap** and **DirectVector** cache solvers achieve **exactly 0 heap allocations** during runtime execution, while the `std::unordered_map` baseline continues to allocate heap memory for every single state discovered.

---

## Defining a Custom Game

Defining a game is as simple as creating a class that matches the C++20 `ImpartialGame` concept constraints:

```cpp
#include "sprague_grundy/solver.hpp"
#include "sprague_grundy/cache_policies.hpp"
#include <iostream>

// 1. Define your custom game class
class CustomSubtractionGame {
public:
    using State = uint64_t;

    // Return a stack-allocated StaticVector to avoid heap allocation
    sg::StaticVector<State, 4> get_valid_moves(State state) const {
        sg::StaticVector<State, 4> moves;
        if (state >= 1) moves.push_back(state - 1);
        if (state >= 3) moves.push_back(state - 3);
        if (state >= 4) moves.push_back(state - 4);
        return moves;
    }
};

int main() {
    CustomSubtractionGame game;
    
    // 2. Instantiate solver with a custom caching policy
    using Cache = sg::DirectVectorCache<CustomSubtractionGame::State, int>;
    sg::SpragueGrundySolver<CustomSubtractionGame, CustomSubtractionGame::State, Cache> solver(game);
    
    // Pre-reserve to guarantee zero-allocations
    solver.reserve_cache(100);

    // 3. Compute Sprague-Grundy value
    int nim_value = solver.compute_grundy(10);
    std::cout << "Grundy value for state 10: " << nim_value << std::endl;

    return 0;
}
```

---

## Build and Run Instructions

### Prerequisites
*   A C++20 compatible compiler (GCC 10+, Clang 10+, or MSVC 2019+).
*   CMake 3.20 or higher.
*   Internet connection (to fetch Google Benchmark via FetchContent).

### Compilation

Build the benchmarking executable using Release configuration to activate LTO and compiler optimization flags:

```bash
# 1. Configure the project
cmake -B build -S . -DCMAKE_BUILD_TYPE=Release

# 2. Build the benchmark target
cmake --build build --config Release
```

### Running the Benchmarks

Run the generated binary to profile execution latencies and allocation metrics:

```bash
# On Linux / macOS / MinGW:
./build/sg_benchmarks

# On Windows (MSVC):
./build/Release/sg_benchmarks.exe
```
