#pragma once

#include "solver.hpp"
#include <vector>
#include <algorithm>
#include <cstdint>

namespace sg::games {

/**
 * @brief Subtraction Game (Dense State Space workload).
 * Starting with a pile of size N, a player can remove K items where K belongs to the subtraction set.
 */
class SubtractionGame {
public:
    using State = uint64_t;

    SubtractionGame(std::vector<State> subtraction_set)
        : subtraction_set_(std::move(subtraction_set)) {
        // Sort subtraction set to optimize transitions loop
        std::sort(subtraction_set_.begin(), subtraction_set_.end());
    }

    /**
     * @brief Generates valid moves from the current state.
     * Uses StaticVector to avoid dynamic allocations.
     */
    StaticVector<State, 16> get_valid_moves(State state) const {
        StaticVector<State, 16> moves;
        for (State sub : subtraction_set_) {
            if (state >= sub) {
                moves.push_back(state - sub);
            } else {
                break; // Subtraction set is sorted
            }
        }
        return moves;
    }

private:
    std::vector<State> subtraction_set_;
};

/**
 * @brief Custom DAG Game (Sparse State Space workload).
 * States are non-contiguous. Transitions generate sparse state coordinates,
 * forcing reliance on hash-based lookups rather than direct array indexing.
 */
class SparseDagGame {
public:
    using State = uint64_t;

    SparseDagGame() = default;

    /**
     * @brief Generates sparse transitions from the current state.
     * Transitions: s/2, s/3, s-7 (if s >= 7).
     * Uses StaticVector to avoid dynamic allocations.
     */
    StaticVector<State, 4> get_valid_moves(State state) const {
        StaticVector<State, 4> moves;
        if (state == 0) {
            return moves; // Terminal state
        }
        
        // Add s / 2 transition
        moves.push_back(state / 2);
        
        // Add s / 3 transition
        moves.push_back(state / 3);

        // Add s - 7 transition
        if (state >= 7) {
            moves.push_back(state - 7);
        }

        return moves;
    }
};

} // namespace sg::games
