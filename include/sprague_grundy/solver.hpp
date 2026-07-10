#pragma once

#include "game_concept.hpp"
#include <vector>
#include <array>
#include <optional>
#include <stdexcept>
#include <algorithm>

namespace sg {

/**
 * @brief A stack-allocated vector with static capacity to prevent dynamic memory allocations.
 * Useful for collecting transition values during depth-first search in low-latency settings.
 */
template<typename T, size_t Capacity>
class StaticVector {
public:
    constexpr StaticVector() = default;

    /**
     * @brief Pushes a value to the vector. Throws if capacity is exceeded.
     */
    constexpr void push_back(const T& val) {
        if (size_ >= Capacity) {
            throw std::out_of_range("StaticVector capacity exceeded");
        }
        data_[size_++] = val;
    }

    /**
     * @brief Returns the number of elements.
     */
    constexpr size_t size() const noexcept { return size_; }

    /**
     * @brief Checks if empty.
     */
    constexpr bool empty() const noexcept { return size_ == 0; }

    // Iterator support
    constexpr T* begin() noexcept { return data_.data(); }
    constexpr T* end() noexcept { return data_.data() + size_; }
    constexpr const T* begin() const noexcept { return data_.data(); }
    constexpr const T* end() const noexcept { return data_.data() + size_; }

    // Element access
    constexpr T& operator[](size_t idx) {
        if (idx >= size_) throw std::out_of_range("StaticVector index out of range");
        return data_[idx];
    }

    constexpr const T& operator[](size_t idx) const {
        if (idx >= size_) throw std::out_of_range("StaticVector index out of range");
        return data_[idx];
    }

private:
    std::array<T, Capacity> data_{};
    size_t size_ = 0;
};

/**
 * @brief An Epoch Array for O(1) buffer-reset MEX calculation.
 * Instead of clearing a boolean array on each step, we increment an epoch counter.
 * A value is considered "marked" if its corresponding array cell holds the current epoch.
 */
class EpochArray {
public:
    EpochArray() = default;

    /**
     * @brief Ensures the buffer has at least the specified size.
     */
    void resize(size_t size) {
        if (size > visited_.size()) {
            visited_.resize(size, 0);
        }
    }

    /**
     * @brief Advances to the next epoch. Handles counter overflow safely.
     */
    void next_epoch() noexcept {
        if (++current_epoch_ == 0) {
            // In the extremely rare event of integer overflow, clear the array and start at epoch 1.
            std::fill(visited_.begin(), visited_.end(), 0);
            current_epoch_ = 1;
        }
    }

    /**
     * @brief Marks a value as visited in the current epoch.
     */
    void mark(size_t value) noexcept {
        if (value < visited_.size()) {
            visited_[value] = current_epoch_;
        }
    }

    /**
     * @brief Checks if a value was visited in the current epoch.
     */
    bool is_marked(size_t value) const noexcept {
        if (value < visited_.size()) {
            return visited_[value] == current_epoch_;
        }
        return false;
    }

    /**
     * @brief Clears all history.
     */
    void clear() noexcept {
        std::fill(visited_.begin(), visited_.end(), 0);
        current_epoch_ = 0;
    }

private:
    std::vector<int> visited_;
    int current_epoch_ = 0;
};

/**
 * @brief Sprague-Grundy Game Theory Solver.
 * Evaluates game states of impartial games to determine winning/losing outcomes and optimal moves.
 * 
 * @tparam Game The game rules class type satisfying the ImpartialGame concept.
 * @tparam State The representation of game positions.
 * @tparam CachePolicy The caching policy (e.g., direct vector, flat hash map, std::unordered_map).
 * @tparam MaxTransitions The maximum number of moves allowed from any single state.
 */
template<typename Game, typename State, typename CachePolicy, size_t MaxTransitions = 128>
requires ImpartialGame<Game, State>
class SpragueGrundySolver {
public:
    /**
     * @brief Construct the solver with a game instance.
     */
    explicit SpragueGrundySolver(Game game) : game_(std::move(game)) {}

    /**
     * @brief Computes the Grundy value (nim-value) of a single state.
     * Uses memoized depth-first search on the game DAG.
     */
    int compute_grundy(const State& state) {
        // 1. Check cache for memoized result
        if (const int* cached = cache_.find(state)) {
            return *cached;
        }

        // 2. Query game transitions (must return an input range of State)
        auto successors = game_.get_valid_moves(state);

        // 3. Collect Grundy values of all successors on the stack (zero heap allocation)
        StaticVector<int, MaxTransitions> successor_values;
        for (const auto& next_state : successors) {
            successor_values.push_back(compute_grundy(next_state));
        }

        // 4. Compute MEX value using the optimized Epoch Array
        int grundy_value = compute_mex(successor_values);

        // 5. Store in cache and return
        cache_.insert_or_assign(state, grundy_value);
        return grundy_value;
    }

    /**
     * @brief Computes the XOR-sum of a composite game consisting of multiple active games.
     */
    int compute_composite_grundy(const std::vector<State>& states) {
        int total_xor_sum = 0;
        for (const auto& state : states) {
            total_xor_sum ^= compute_grundy(state);
        }
        return total_xor_sum;
    }

    /**
     * @brief Return structure for composite game winning moves.
     */
    struct CompositeMove {
        size_t game_index;   ///< The index of the sub-game in which to make a move.
        State next_state;    ///< The new state that the selected sub-game should transition to.
    };

    /**
     * @brief Finds the optimal next move for a composite game.
     * Returns std::nullopt if the current position is a losing state (XOR-sum == 0).
     */
    std::optional<CompositeMove> get_optimal_composite_move(const std::vector<State>& states) {
        int total_xor_sum = 0;
        
        // Stack vector to hold individual Grundy values (avoid heap allocations)
        StaticVector<int, MaxTransitions> g_values;
        if (states.size() > MaxTransitions) {
            throw std::runtime_error("Number of sub-games exceeds MaxTransitions limit");
        }

        for (const auto& state : states) {
            int g = compute_grundy(state);
            g_values.push_back(g);
            total_xor_sum ^= g;
        }

        if (total_xor_sum == 0) {
            return std::nullopt; // Losing state: no winning move exists under normal play
        }

        // A winning move exists by choosing a sub-game i where g_i XOR total_xor_sum < g_i,
        // and transitioning that sub-game to a state with Grundy value (g_i XOR total_xor_sum).
        for (size_t i = 0; i < states.size(); ++i) {
            int target_value = g_values[i] ^ total_xor_sum;
            if (target_value < g_values[i]) {
                for (const auto& next_state : game_.get_valid_moves(states[i])) {
                    if (compute_grundy(next_state) == target_value) {
                        return CompositeMove{i, next_state};
                    }
                }
            }
        }

        return std::nullopt;
    }

    /**
     * @brief Clears the solver's cache and resets the epoch array.
     */
    void clear_cache() {
        cache_.clear();
        mex_epochs_.clear();
    }

    /**
     * @brief Pre-allocates memory for the cache.
     */
    void reserve_cache(size_t capacity) {
        cache_.reserve(capacity);
    }

    /**
     * @brief Access the internal cache representation.
     */
    const CachePolicy& get_cache() const noexcept {
        return cache_;
    }

private:
    /**
     * @brief Computes the Minimum Excluded Value (MEX) of a collection of successor values.
     * Operates in O(S) time where S is the number of successor values, utilizing the Epoch Array.
     */
    template<size_t N>
    int compute_mex(const StaticVector<int, N>& successor_values) const {
        size_t s = successor_values.size();
        if (s == 0) {
            return 0;
        }

        // Resizing is a no-op if the epoch array is already large enough.
        // The maximum possible MEX of a set of size S is S.
        // Therefore, we only need to track elements up to index S (inclusive), requiring size S + 1.
        mex_epochs_.resize(s + 1);
        mex_epochs_.next_epoch();

        // Mark seen values within the valid range [0, s]
        for (size_t i = 0; i < s; ++i) {
            int val = successor_values[i];
            if (val >= 0 && static_cast<size_t>(val) <= s) {
                mex_epochs_.mark(static_cast<size_t>(val));
            }
        }

        // Find the first value not present in the current epoch
        for (size_t i = 0; i <= s; ++i) {
            if (!mex_epochs_.is_marked(i)) {
                return static_cast<int>(i);
            }
        }

        return static_cast<int>(s + 1);
    }

    Game game_;
    CachePolicy cache_;
    mutable EpochArray mex_epochs_;
};

} // namespace sg
