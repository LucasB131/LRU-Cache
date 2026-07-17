// Benchmarks three approaches to serving concurrent "song lookup"
// requests against a simulated slow database:
//
//   1. No cache (baseline)         -- every request hits the "database"
//   2. ThreadSafeLRUCache          -- single global mutex
//   3. ShardedLRUCache             -- N independently-locked shards
//
// Requests are drawn from a Zipfian distribution so a small number of
// songs are looked up far more often than the rest, simulating realistic
// popularity-skewed traffic (see include/zipfian_generator.h).
//
// Usage: ./benchmark [totalSongs] [cacheCapacity] [requestsPerThread]

#include <iostream>
#include <iomanip>
#include <vector>
#include <thread>
#include <chrono>
#include <functional>

#include "song_database.h"
#include "zipfian_generator.h"
#include "thread_safe_lru_cache.h"
#include "sharded_lru_cache.h"

using Clock = std::chrono::steady_clock;

struct BenchmarkResult {
    std::string label;
    long long totalTimeMs;
    double hitRate; // N/A (-1) for the no-cache baseline
};

// Runs `requestsPerThread` lookups per thread across `numThreads` threads,
// where each lookup either hits the cache or falls back to `db.fetch()`.
// `lookup` encapsulates the cache-specific get/put logic so the same
// driver works for both cache implementations.
template <typename LookupFn>
BenchmarkResult runBenchmark(const std::string& label,
                              const SongDatabase& db,
                              int numThreads,
                              int requestsPerThread,
                              LookupFn lookup) {
    auto start = Clock::now();

    std::vector<std::thread> threads;
    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back([&, t]() {
            // Each thread gets its own generator (thread-local RNG state)
            // but all draw from the same Zipfian shape, so popular songs
            // are hot across all threads simultaneously -- like real
            // concurrent users all searching for the same trending song.
            ZipfianGenerator zipf(db.size(), /*skew=*/1.2);
            for (int i = 0; i < requestsPerThread; ++i) {
                int songId = db.idAt(zipf.next());
                lookup(songId);
            }
        });
    }
    for (auto& th : threads) th.join();

    auto end = Clock::now();
    long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    return {label, ms, -1.0};
}

int main(int argc, char** argv) {
    size_t totalSongs = argc > 1 ? std::stoul(argv[1]) : 5000;
    size_t cacheCapacity = argc > 2 ? std::stoul(argv[2]) : 200;
    int requestsPerThread = argc > 3 ? std::stoi(argv[3]) : 2000;

    SongDatabase db(totalSongs, /*simulatedLatencyMs=*/20);

    std::cout << "Song database size: " << db.size() << "\n";
    std::cout << "Cache capacity:     " << cacheCapacity << "\n";
    std::cout << "Requests/thread:    " << requestsPerThread << "\n\n";

    std::vector<int> threadCounts = {1, 2, 4, 8, 16};
    std::vector<BenchmarkResult> results;

    for (int numThreads : threadCounts) {
        // 1. No cache -- every request pays the full simulated DB latency.
        {
            auto result = runBenchmark(
                "No cache        (" + std::to_string(numThreads) + " threads)",
                db, numThreads, requestsPerThread,
                [&](int songId) { (void)db.fetch(songId); });
            results.push_back(result);
        }

        // 2. Single-mutex thread-safe cache.
        {
            ThreadSafeLRUCache<int, SongMetadata> cache(cacheCapacity);
            auto result = runBenchmark(
                "Single-mutex    (" + std::to_string(numThreads) + " threads)",
                db, numThreads, requestsPerThread,
                [&](int songId) {
                    auto hit = cache.get(songId);
                    if (!hit) {
                        SongMetadata data = db.fetch(songId);
                        cache.put(songId, data);
                    }
                });
            result.hitRate = cache.hitRate();
            results.push_back(result);
        }

        // 3. Sharded cache (16 shards).
        {
            ShardedLRUCache<int, SongMetadata> cache(cacheCapacity, /*numShards=*/16);
            auto result = runBenchmark(
                "Sharded (16)    (" + std::to_string(numThreads) + " threads)",
                db, numThreads, requestsPerThread,
                [&](int songId) {
                    auto hit = cache.get(songId);
                    if (!hit) {
                        SongMetadata data = db.fetch(songId);
                        cache.put(songId, data);
                    }
                });
            result.hitRate = cache.hitRate();
            results.push_back(result);
        }
    }

    std::cout << std::left << std::setw(28) << "Configuration"
              << std::setw(14) << "Time (ms)"
              << "Hit rate\n";
    std::cout << std::string(56, '-') << "\n";
    for (const auto& r : results) {
        std::cout << std::left << std::setw(28) << r.label
                   << std::setw(14) << r.totalTimeMs;
        if (r.hitRate >= 0) {
            std::cout << std::fixed << std::setprecision(1) << (r.hitRate * 100) << "%";
        } else {
            std::cout << "N/A";
        }
        std::cout << "\n";
    }

    std::cout << "\nCopy this table (or redirect this program's output to a "
                 "file) into results/ and paste a summary into the README.\n";

    return 0;
}
