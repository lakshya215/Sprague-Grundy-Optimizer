# ⚡ Sprague-Grundy Game Theory Engine 

[![C++20](https://img.shields.io/badge/C++-20-blue.svg)](https://isocpp.org/)
[![CMake](https://img.shields.io/badge/CMake-3.14+-green.svg)](https://cmake.org/)
[![Google Benchmark](https://img.shields.io/badge/Benchmarked-Google%20Benchmark-red.svg)](https://github.com/google/benchmark)

An ultra-low-latency, zero-allocation C++20 engine for evaluating impartial combinatorial games using the Sprague-Grundy theorem. 

This project was engineered to solve complex state-space DAG traversals with maximum hardware efficiency, heavily prioritizing L1/L2 cache locality, compile-time polymorphism, and custom memory management to bypass the bottlenecks of the C++ standard library.

## 🧠 Architecture & Low-Latency Optimizations

To achieve extreme state evaluation speeds, this engine implements several advanced systems programming techniques:

* **Zero-Cost Abstractions via C++20 Concepts:** Game rules are defined using C++20 Concepts rather than abstract base classes. This enforces compile-time monomorphization, completely eliminating virtual table (vtable) lookup overhead and allowing the compiler to aggressively inline the state transition logic.
* **Custom Memory Architecture:** Node-based containers like `std::unordered_map` induce cache-thrashing and heap fragmentation. This engine implements custom caching policies:
  * **Direct Vector Cache:** An $O(1)$ direct-addressed array for dense integer state spaces.
  * **Flat Open-Addressing Hash Map:** A contiguous memory hash map utilizing linear probing to ensure maximum cache-line utilization for sparse state spaces (e.g., DAG coordinate traversal).
* **O(1) MEX Calculation (Epoch Array):** The Minimum Excluded (MEX) value function calculates the Grundy value of a state. Instead of clearing a boolean array in $O(N)$ time on every computation step, the solver utilizes a pre-allocated "Epoch Array." By incrementing a global epoch integer, the buffer is virtually reset in $O(1)$ time, yielding massive speedups during deep recursive depth-first searches.
* **Zero-Allocation Stack Buffers:** Heap allocations inside the DP traversal are strictly forbidden. The engine uses statically-sized, stack-allocated vectors to collect child states.

## 📊 Performance Benchmarking

Performance is measured using **Google Benchmark**. A custom global `operator new` allocator was injected during benchmarking to intercept and track dynamic heap allocations, proving the efficiency of the custom cache policies.

*Note: Benchmarks run on a 16-thread 3.19 GHz CPU evaluating a heavy dense subtraction state space.*

| Cache Strategy | Dynamic Allocations | Latency per State |
| :--- | :--- | :--- |
| `std::unordered_map` (Baseline) | ~500,000 | ~154.0 ms |
| **Flat Hash Map (Optimized)** | 4 | ~78.2 ms |
| **Direct Vector (Optimized)** | 4 | **~19.3 ms** |

*The custom memory implementations successfully eliminated half a million dynamic heap allocations, providing an **~8x speedup (88% latency reduction)** over the standard library baseline by keeping the CPU pipeline fed and avoiding system calls to the OS kernel.*

## 🚀 Build Instructions

This project uses CMake and requires a compiler that supports C++20. Google Benchmark is fetched automatically via `FetchContent`.

```bash
# 1. Clone the repository
git clone [https://github.com/YOUR_USERNAME/Sprague-Grundy-Engine.git](https://github.com/YOUR_USERNAME/Sprague-Grundy-Engine.git)
cd Sprague-Grundy-Engine

# 2. Generate build files (Release mode for maximum optimization)
mkdir build
cd build
cmake .. -G "Visual Studio 17 2022" -A x64

# 3. Compile the benchmarking suite
cmake --build . --config Release

# 4. Run the benchmarks
.\Release\sg_benchmarks.exe
