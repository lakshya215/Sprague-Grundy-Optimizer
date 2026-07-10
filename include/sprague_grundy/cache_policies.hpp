#pragma once

#include <vector>
#include <unordered_map>
#include <algorithm>
#include <cstdint>
#include <concepts>

namespace sg {

/**
 * @brief Cache policy wrapper for std::unordered_map (Baseline).
 * High allocation overhead and poor cache locality, but flexible.
 */
template<typename Key, typename Value>
class UnorderedMapCache {
public:
    void insert_or_assign(const Key& key, Value val) {
        table_[key] = val;
    }

    const Value* find(const Key& key) const {
        auto it = table_.find(key);
        if (it == table_.end()) {
            return nullptr;
        }
        return &it->second;
    }

    void clear() {
        table_.clear();
    }

    void reserve(size_t capacity) {
        table_.reserve(capacity);
    }

private:
    std::unordered_map<Key, Value> table_;
};

/**
 * @brief Custom flat open-addressing hash map with linear probing (Optimized 1).
 * High cache locality, single heap allocation for the table, low-latency execution.
 */
template<typename Key, typename Value>
class FlatHashMapCache {
public:
    enum class SlotStatus : uint8_t {
        Empty,
        Occupied
    };

    struct Entry {
        Key key{};
        Value value{};
        SlotStatus status = SlotStatus::Empty;
    };

    FlatHashMapCache() : FlatHashMapCache(16) {}

    explicit FlatHashMapCache(size_t capacity) {
        // Round up to next power of 2 for fast modulo using bitwise AND
        size_t cap = 1;
        while (cap < capacity) {
            cap <<= 1;
        }
        capacity_ = cap;
        table_.resize(capacity_);
    }

    void reserve(size_t capacity) {
        // Multiply by 1.5 to maintain a max load factor of ~66% after reserving
        size_t target = (capacity * 3) / 2;
        if (target <= capacity_) return;

        FlatHashMapCache new_cache(target);
        for (const auto& entry : table_) {
            if (entry.status == SlotStatus::Occupied) {
                new_cache.insert_or_assign(entry.key, entry.value);
            }
        }
        *this = std::move(new_cache);
    }

    void insert_or_assign(const Key& key, Value val) {
        // Enforce load factor limit (70%)
        if (size_ * 10 >= capacity_ * 7) {
            reserve(capacity_ * 2);
        }

        size_t idx = hash(key) & (capacity_ - 1);
        while (table_[idx].status == SlotStatus::Occupied) {
            if (table_[idx].key == key) {
                table_[idx].value = val;
                return;
            }
            idx = (idx + 1) & (capacity_ - 1);
        }

        table_[idx].key = key;
        table_[idx].value = val;
        table_[idx].status = SlotStatus::Occupied;
        size_++;
    }

    const Value* find(const Key& key) const {
        size_t idx = hash(key) & (capacity_ - 1);
        while (table_[idx].status == SlotStatus::Occupied) {
            if (table_[idx].key == key) {
                return &table_[idx].value;
            }
            idx = (idx + 1) & (capacity_ - 1);
        }
        return nullptr;
    }

    void clear() {
        std::fill(table_.begin(), table_.end(), Entry{});
        size_ = 0;
    }

private:
    // A fast mixer hash function for integers
    static size_t hash(const Key& key) {
        uint64_t x = 0;
        if constexpr (std::convertible_to<Key, uint64_t>) {
            x = static_cast<uint64_t>(key);
        } else {
            x = std::hash<Key>{}(key);
        }
        x ^= x >> 30;
        x *= 0xbf58476d1ce4e5b9ULL;
        x ^= x >> 27;
        x *= 0x94d049bb133111ebULL;
        x ^= x >> 31;
        return static_cast<size_t>(x);
    }

    std::vector<Entry> table_;
    size_t size_ = 0;
    size_t capacity_ = 0;
};

/**
 * @brief Direct-addressed vector cache (Optimized 2).
 * Fast O(1) direct indexing. Assumes Key is convertible to size_t.
 * Excellent for dense, contiguous state spaces (e.g. state representing pile size).
 */
template<typename Key, typename Value, Value EmptyValue = -1>
class DirectVectorCache {
public:
    DirectVectorCache() = default;

    explicit DirectVectorCache(size_t max_size) : table_(max_size, EmptyValue) {}

    void reserve(size_t capacity) {
        if (capacity > table_.size()) {
            table_.resize(capacity, EmptyValue);
        }
    }

    void insert_or_assign(const Key& key, Value val) {
        size_t idx = static_cast<size_t>(key);
        if (idx >= table_.size()) {
            table_.resize(std::max(table_.size() * 2, idx + 1), EmptyValue);
        }
        table_[idx] = val;
    }

    const Value* find(const Key& key) const {
        size_t idx = static_cast<size_t>(key);
        if (idx >= table_.size() || table_[idx] == EmptyValue) {
            return nullptr;
        }
        return &table_[idx];
    }

    void clear() {
        std::fill(table_.begin(), table_.end(), EmptyValue);
    }

private:
    std::vector<Value> table_;
};

} // namespace sg
