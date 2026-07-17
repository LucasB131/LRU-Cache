#ifndef THREAD_SAFE_LRU_CACHE_H
#define THREAD_SAFE_LRU_CACHE_H

#include <mutex>
#include <optional>
#include "lru_cache.h"

// Thread-safe wrapper around LRUCache using a single mutex guarding the
// entire structure. Simple and correct, but every get()/put() call from
// any thread serializes on the same lock -- this is intentionally the
// "naive" baseline that ShardedLRUCache is benchmarked against.
template <typename Key, typename Value>
class ThreadSafeLRUCache {
public:
    explicit ThreadSafeLRUCache(size_t capacity) : cache_(capacity) {}

    std::optional<Value> get(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        return cache_.get(key);
    }

    void put(const Key& key, const Value& value) {
        std::lock_guard<std::mutex> lock(mutex_);
        cache_.put(key, value);
    }

    size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return cache_.size();
    }

    size_t hitCount() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return cache_.hitCount();
    }

    size_t missCount() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return cache_.missCount();
    }

    double hitRate() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return cache_.hitRate();
    }

private:
    mutable std::mutex mutex_;
    LRUCache<Key, Value> cache_;
};

#endif // THREAD_SAFE_LRU_CACHE_H
