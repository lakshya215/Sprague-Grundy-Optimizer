#pragma once
#include <concepts>
#include <ranges>
#include <functional>

namespace sg {

/**
 * @brief Concept verifying that a type can be hashed using std::hash.
 */
template<typename T>
concept Hashable = requires(T a) {
    { std::hash<T>{}(a) } -> std::convertible_to<std::size_t>;
};

/**
 * @brief Concept defining a valid GameState.
 * A state must be equality comparable and hashable.
 */
template<typename S>
concept GameState = std::equality_comparable<S> && Hashable<S>;

/**
 * @brief Concept defining an ImpartialGame.
 * The game object must specify how to transition from a given state.
 * Specifically, calling `get_valid_moves(state)` must return an input range of successor states.
 */
template<typename G, typename S>
concept ImpartialGame = GameState<S> && requires(G game, const S& state) {
    // get_valid_moves(state) returns a range of successor states.
    { game.get_valid_moves(state) } -> std::ranges::input_range;
    
    // The range's elements must be convertible to the State type S.
    requires std::convertible_to<std::ranges::range_value_t<decltype(game.get_valid_moves(state))>, S>;
};

} // namespace sg
