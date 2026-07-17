#include <gtest/gtest.h>
#include <thread>
#include <vector>
#include <atomic>
#include "lru_cache.h"
#include "thread_safe_lru_cache.h"
#include "sharded_lru_cache.h"

// ---------------- LRUCache (single-threaded) ----------------

TEST(LRUCacheTest, PutAndGetBasic) {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");

    EXPECT_EQ(cache.get(1), "one");
    EXPECT_EQ(cache.get(2), "two");
}

TEST(LRUCacheTest, GetMissingKeyReturnsNullopt) {
    LRUCache<int, std::string> cache(2);
    EXPECT_EQ(cache.get(42), std::nullopt);
}

TEST(LRUCacheTest, EvictsLeastRecentlyUsedWhenFull) {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(3, "three"); // capacity 2 -> should evict key 1 (LRU)

    EXPECT_EQ(cache.get(1), std::nullopt);
    EXPECT_EQ(cache.get(2), "two");
    EXPECT_EQ(cache.get(3), "three");
}

TEST(LRUCacheTest, GetRefreshesRecency) {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.get(1);            // key 1 is now most-recently-used
    cache.put(3, "three");   // should evict key 2, not key 1

    EXPECT_EQ(cache.get(1), "one");
    EXPECT_EQ(cache.get(2), std::nullopt);
    EXPECT_EQ(cache.get(3), "three");
}

TEST(LRUCacheTest, PutExistingKeyUpdatesValueAndRecency) {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.put(2, "two");
    cache.put(1, "ONE-updated"); // updates value, refreshes recency
    cache.put(3, "three");      // should evict key 2, not key 1

    EXPECT_EQ(cache.get(1), "ONE-updated");
    EXPECT_EQ(cache.get(2), std::nullopt);
}

TEST(LRUCacheTest, HitRateTracksCorrectly) {
    LRUCache<int, std::string> cache(2);
    cache.put(1, "one");
    cache.get(1);   // hit
    cache.get(99);  // miss
    cache.get(1);   // hit

    EXPECT_EQ(cache.hitCount(), 2u);
    EXPECT_EQ(cache.missCount(), 1u);
    EXPECT_NEAR(cache.hitRate(), 2.0 / 3.0, 1e-9);
}

TEST(LRUCacheTest, ZeroCapacityThrows) {
    EXPECT_THROW((LRUCache<int, int>(0)), std::invalid_argument);
}

// ---------------- ThreadSafeLRUCache ----------------

TEST(ThreadSafeLRUCacheTest, ConcurrentAccessDoesNotCorruptState) {
    ThreadSafeLRUCache<int, int> cache(100);
    constexpr int numThreads = 8;
    constexpr int opsPerThread = 5000;

    std::vector<std::thread> threads;
    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&cache, t, opsPerThread]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 50;
                cache.put(key, key * 10);
                cache.get(key);
            }
        });
    }
    for (auto& th : threads) th.join();

    // Correctness bar for this test: no crash/hang/UB across threads,
    // and the cache still behaves sanely afterward.
    EXPECT_LE(cache.size(), 100u);
}

// ---------------- ShardedLRUCache ----------------

TEST(ShardedLRUCacheTest, BasicPutAndGet) {
    ShardedLRUCache<int, std::string> cache(100, /*numShards=*/4);
    cache.put(1, "one");
    cache.put(2, "two");

    EXPECT_EQ(cache.get(1), "one");
    EXPECT_EQ(cache.get(2), "two");
    EXPECT_EQ(cache.get(999), std::nullopt);
}

TEST(ShardedLRUCacheTest, ConcurrentAccessDoesNotCorruptState) {
    ShardedLRUCache<int, int> cache(200, /*numShards=*/8);
    constexpr int numThreads = 8;
    constexpr int opsPerThread = 5000;

    std::vector<std::thread> threads;
    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&cache, t, opsPerThread]() {
            for (int i = 0; i < opsPerThread; ++i) {
                int key = (t * opsPerThread + i) % 100;
                cache.put(key, key * 10);
                cache.get(key);
            }
        });
    }
    for (auto& th : threads) th.join();

    SUCCEED(); // reaching here without crash/hang is the test
}