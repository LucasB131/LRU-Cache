#ifndef SHARDED_LRU_CACHE_H
#define SHARDED_LRU_CACHE_H

#include <vector>
#include <memory>
#include <functional>
#include "thread_safe_lru_cache.h"

// Splits the cache into N independent shards, each with its own mutex.
// A key is routed to a shard by hashing it, so threads operating on keys
// that land in different shards no longer contend for the same lock --
// this reduces contention compared to ThreadSafeLRUCache's single global
// mutex, at the cost of splitting `capacity` across shards (so eviction
// happens per-shard, not globally across the whole cache).
template <typename Key, typename Value>
class ShardedLRUCache {
public:
    ShardedLRUCache(size_t totalCapacity, size_t numShards = 16)
        : numShards_(numShards) {
        size_t perShardCapacity = std::max<size_t>(1, totalCapacity / numShards_);
        shards_.reserve(numShards_);
        for (size_t i = 0; i < numShards_; ++i) {
            shards_.push_back(std::make_unique<ThreadSafeLRUCache<Key, Value>>(perShardCapacity));
        }
    }

    std::optional<Value> get(const Key& key) {
        return shardFor(key).get(key);
    }

    void put(const Key& key, const Value& value) {
        shardFor(key).put(key, value);
    }

    size_t hitCount() const {
        size_t total = 0;
        for (const auto& shard : shards_) total += shard->hitCount();
        return total;
    }

    size_t missCount() const {
        size_t total = 0;
        for (const auto& shard : shards_) total += shard->missCount();
        return total;
    }

    double hitRate() const {
        size_t h = hitCount(), m = missCount();
        size_t total = h + m;
        return total == 0 ? 0.0 : static_cast<double>(h) / total;
    }

private:
    ThreadSafeLRUCache<Key, Value>& shardFor(const Key& key) {
        size_t idx = std::hash<Key>{}(key) % numShards_;
        return *shards_[idx];
    }

    size_t numShards_;
    std::vector<std::unique_ptr<ThreadSafeLRUCache<Key, Value>>> shards_;
};

#endif // SHARDED_LRU_CACHE_H
