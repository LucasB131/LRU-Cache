![CI](https://github.com/LucasB131/LRU-Cache/actions/workflows/ci.yml/badge.svg)

# Concurrent LRU Cache

A thread-safe, sharded LRU (Least Recently Used) cache implemented in C++,
benchmarked against a simulated "song metadata database" under realistic,
popularity-skewed concurrent load.

## Why this project exists

Caching is one of the most common building blocks in real backend systems
(browser caches, CDN edge caches, database block caches, in-memory
application caches). This project builds one from scratch to demonstrate:

- A correct O(1) LRU eviction policy (hash map + doubly linked list)
- Thread-safety under concurrent access (the part that's hard to fake
  understanding of without having actually built it)
- A measured, not assumed, performance improvement from a naive
  single-mutex design to a sharded design that reduces lock contention

## The scenario

Imagine a "search for a song" endpoint backed by a slow database (disk
I/O / network round-trip). To avoid re-fetching the same songs over and
over, recently-looked-up songs are kept in an in-memory LRU cache.

Real-world traffic isn't uniform -- a small number of songs get searched
constantly (think: current top hits) while the vast majority are rarely
touched. This is modeled with a **Zipfian distribution**
(`include/zipfian_generator.h`), the standard way to simulate real-world
popularity skew (word frequency, city size, and song plays all tend to
follow this pattern).

**Note on data:** the "database" stores song *metadata* only (title,
artist, album, duration, genre) -- no lyrics -- to sidestep any copyright
concerns around storing lyric text in a public repo. A handful of real,
well-known songs are seeded for flavor; the rest of the dataset (up to
several thousand entries) is generated synthetically so the cache has
enough scale to make eviction and hit-rate measurements meaningful.

**Note on the artificial delay:** a real production database is slow
because of network round-trips, disk I/O, and operating at a much larger
scale than a laptop-sized demo can replicate. To make the cache's
speedup measurable here, `SongDatabase::fetch()` deliberately sleeps for
~20ms per call to simulate that latency -- this is a standard technique
for demo/benchmark projects at this scale, not an oversight.

## Design

```
include/
  lru_cache.h              Single-threaded LRU cache (hash map + doubly linked list)
  thread_safe_lru_cache.h  Wraps LRUCache with a single global mutex
  sharded_lru_cache.h      N independently-locked shards, keyed by hash(key) % N
  song_database.h          Simulated slow "database" of song metadata
  zipfian_generator.h      Popularity-skewed random key generator
```

**Single mutex vs. sharded:** the single-mutex version serializes every
`get`/`put` call across all threads on one lock, so throughput degrades
as more threads contend for it. The sharded version splits the cache
into N shards, each with its own lock; a key only contends with other
keys that hash into the same shard, so unrelated requests can proceed
in parallel. This is the same idea used by real concurrent hash maps
and caches (e.g. Java's `ConcurrentHashMap`) to reduce contention
without giving up thread safety.

## Building and running

Requires CMake 3.14+ and a C++17 compiler.

```bash
mkdir build && cd build
cmake ..
cmake --build .

# Run the benchmark (args: totalSongs cacheCapacity requestsPerThread)
./benchmark 5000 200 2000

# Run the unit tests
ctest --output-on-failure
```

## Benchmark results

Run on Windows (MSVC), 5,000 songs, cache capacity 200, 2,000 requests/thread,
3ms simulated database latency per miss:

| Threads | No cache (ms) | Single-mutex (ms) | Sharded (ms) | Hit rate |
|---------|---------------|--------------------|--------------|----------|
| 1       | 32,249        | 8,697              | 8,889        | ~73%     |
| 2       | 31,559        | 8,378              | 8,622        | ~74%     |
| 4       | 31,622        | 8,030              | 8,472        | ~75%     |
| 8       | 31,570        | 8,147              | 8,274        | ~75%     |
| 16      | 31,815        | 8,226              | 8,434        | ~75%     |

**Takeaways:**

- Caching gives a consistent **~3.8x speedup** over no cache, matching the
  observed ~73-75% hit rate under Zipfian-distributed (popularity-skewed)
  traffic -- roughly three out of four requests never have to touch the
  simulated "database" at all.
- "No cache" time stays flat across thread counts, as expected: threads run
  in true parallel with no shared lock, so wall-clock time reflects one
  thread's sequential workload, not the sum of all threads' work.
- Sharding did **not** outperform the single-mutex version at this workload.
  The simulated

## Possible extensions

- TTL (time-to-live) expiration for cache entries
- Persist cache state to disk and reload on startup
- Wrap the cache behind a small TCP server (accept `GET`/`PUT` over a
  socket) to make it closer to a minimal Redis/Memcached clone

## License

MIT -- see [LICENSE](LICENSE).
