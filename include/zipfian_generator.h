#ifndef ZIPFIAN_GENERATOR_H
#define ZIPFIAN_GENERATOR_H

#include <vector>
#include <random>
#include <cmath>
#include <numeric>

// Generates random integers in [0, n) following a Zipfian distribution:
// rank 0 (the "most popular" item) is picked roughly `skew`x more often
// than rank 1, which is picked more often than rank 2, and so on
// (frequency proportional to 1 / rank^skew). This is the standard model
// for real-world popularity skew -- a small number of items (top songs,
// top search queries, top web pages) account for a disproportionate
// share of all requests, and the long tail is rarely touched.
//
// Used here to simulate "a few songs get searched constantly, most songs
// almost never do" -- which is what makes the LRU cache's hit rate
// meaningful to measure (see README for why a uniform-random access
// pattern would not demonstrate anything interesting).
class ZipfianGenerator {
public:
    ZipfianGenerator(size_t n, double skew = 1.0)
        : n_(n), dist_(0.0, 1.0), gen_(std::random_device{}()) {
        // Precompute the cumulative distribution function so sampling
        // is a single binary search (O(log n)) per draw.
        cdf_.resize(n_);
        double sumOfInverse = 0.0;
        for (size_t i = 1; i <= n_; ++i) {
            sumOfInverse += 1.0 / std::pow(static_cast<double>(i), skew);
        }
        double cumulative = 0.0;
        for (size_t i = 1; i <= n_; ++i) {
            cumulative += (1.0 / std::pow(static_cast<double>(i), skew)) / sumOfInverse;
            cdf_[i - 1] = cumulative;
        }
    }

    // Returns a random index in [0, n) -- lower indices are drawn far
    // more often than higher ones.
    size_t next() {
        double r = dist_(gen_);
        auto it = std::lower_bound(cdf_.begin(), cdf_.end(), r);
        return static_cast<size_t>(std::distance(cdf_.begin(), it));
    }

private:
    size_t n_;
    std::vector<double> cdf_;
    std::uniform_real_distribution<double> dist_;
    std::mt19937 gen_;
};

#endif // ZIPFIAN_GENERATOR_H
