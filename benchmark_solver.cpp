#include <benchmark/benchmark.h>
#include "sprague_grundy/solver.hpp"
#include "sprague_grundy/cache_policies.hpp"
#include "sprague_grundy/games.hpp"
#include <iostream>
#include <atomic>
#include <new>
#include <cstdlib>

// ============================================================================
// Global Heap Allocation Tracker (Low-Latency Systems Engineering)
// ============================================================================
std::atomic<size_t> g_allocation_count{0};

void* operator new(std::size_t size) {
    g_allocation_count.fetch_add(1, std::memory_order_relaxed);
    void* p = std::malloc(size);
    if (!p) throw std::bad_alloc();
    return p;
}

void operator delete(void* p) noexcept {
    std::free(p);
}

void operator delete(void* p, std::size_t) noexcept {
    std::free(p);
}

void* operator new[](std::size_t size) {
    g_allocation_count.fetch_add(1, std::memory_order_relaxed);
    void* p = std::malloc(size);
    if (!p) throw std::bad_alloc();
    return p;
}

void operator delete[](void* p) noexcept {
    std::free(p);
}

void operator delete[](void* p, std::size_t) noexcept {
    std::free(p);
}

// ============================================================================
// Benchmarking Workloads and Configurations
// ============================================================================

constexpr uint64_t DENSE_STATE_LIMIT = 500'000;
// We use a slightly smaller limit for sparse traversal to run benchmarks quickly
// but large enough to demonstrate caching and sparse hashing efficiency.
constexpr uint64_t SPARSE_START_STATE = 1'000'000; 

// ----------------------------------------------------------------------------
// 1. Dense State Space: Subtraction Game
// ----------------------------------------------------------------------------

template <typename CachePolicy>
void BM_Dense_Subtraction(benchmark::State& state) {
    using Game = sg::games::SubtractionGame;
    using Solver = sg::SpragueGrundySolver<Game, Game::State, CachePolicy>;

    Game game({1, 2, 3, 5, 7});
    
    for (auto _ : state) {
        state.PauseTiming();
        Solver solver(game);
        // Pre-reserve the cache to separate the allocation profiling of
        // initialization vs runtime execution.
        solver.reserve_cache(DENSE_STATE_LIMIT + 1);
        
        g_allocation_count.store(0, std::memory_order_release);
        state.ResumeTiming();

        // Standard subtraction game has dense states.
        // We traverse bottom-up to prevent stack overflow from deep recursion,
        // which simulates populating the cache incrementally.
        for (uint64_t i = 0; i <= DENSE_STATE_LIMIT; ++i) {
            int result = solver.compute_grundy(i);
            benchmark::DoNotOptimize(result);
        }
        
        benchmark::ClobberMemory();
        state.PauseTiming();
        
        // Track the allocation counts incurred during solver execution
        state.counters["Allocations"] = g_allocation_count.load(std::memory_order_acquire);
        state.ResumeTiming();
    }
}

// ----------------------------------------------------------------------------
// 2. Sparse State Space: Custom DAG Game
// ----------------------------------------------------------------------------

template <typename CachePolicy>
void BM_Sparse_DAG(benchmark::State& state) {
    using Game = sg::games::SparseDagGame;
    using Solver = sg::SpragueGrundySolver<Game, Game::State, CachePolicy>;

    Game game;

    for (auto _ : state) {
        state.PauseTiming();
        Solver solver(game);
        // Pre-reserve cache for the estimated sparse states visited
        solver.reserve_cache(100'000);
        
        g_allocation_count.store(0, std::memory_order_release);
        state.ResumeTiming();

        // Sparse DAG game has a logarithmic recursion depth due to division transitions.
        // Direct top-down execution is safe from stack overflow.
        int result = solver.compute_grundy(SPARSE_START_STATE);
        benchmark::DoNotOptimize(result);
        
        benchmark::ClobberMemory();
        state.PauseTiming();
        
        // Track the allocation counts incurred during solver execution
        state.counters["Allocations"] = g_allocation_count.load(std::memory_order_acquire);
        state.ResumeTiming();
    }
}

// ============================================================================
// Benchmark Registrations
// ============================================================================

// Register Dense Subtraction Benchmarks
BENCHMARK_TEMPLATE(BM_Dense_Subtraction, sg::UnorderedMapCache<uint64_t, int>)
    ->Name("BM_Dense_Subtraction_Baseline_UnorderedMap")
    ->Unit(benchmark::kMillisecond);

BENCHMARK_TEMPLATE(BM_Dense_Subtraction, sg::FlatHashMapCache<uint64_t, int>)
    ->Name("BM_Dense_Subtraction_Optimized1_FlatHashMap")
    ->Unit(benchmark::kMillisecond);

BENCHMARK_TEMPLATE(BM_Dense_Subtraction, sg::DirectVectorCache<uint64_t, int>)
    ->Name("BM_Dense_Subtraction_Optimized2_DirectVector")
    ->Unit(benchmark::kMillisecond);

// Register Sparse DAG Benchmarks
BENCHMARK_TEMPLATE(BM_Sparse_DAG, sg::UnorderedMapCache<uint64_t, int>)
    ->Name("BM_Sparse_DAG_Baseline_UnorderedMap")
    ->Unit(benchmark::kMillisecond);

BENCHMARK_TEMPLATE(BM_Sparse_DAG, sg::FlatHashMapCache<uint64_t, int>)
    ->Name("BM_Sparse_DAG_Optimized1_FlatHashMap")
    ->Unit(benchmark::kMillisecond);

// Note: DirectVectorCache is omitted for Sparse DAG benchmark since the state space
// contains sparse, large numbers (up to 1,000,000) which makes direct-vector pre-allocation
// suboptimal and demonstrates why FlatHashMap is required for sparse state spaces.

BENCHMARK_MAIN();
