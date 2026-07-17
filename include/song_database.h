#ifndef SONG_DATABASE_H
#define SONG_DATABASE_H

#include <string>
#include <vector>
#include <thread>
#include <chrono>
#include <sstream>

// Song metadata only (title/artist/album/duration/genre) -- deliberately
// no lyrics, to avoid any copyright concerns around storing song lyric
// text in a public repo. Metadata demonstrates the caching behavior just
// as well, since the cache only cares about "value is expensive to fetch,"
// not what's inside it.
struct SongMetadata {
    int id = 0;
    std::string title;
    std::string artist;
    std::string album;
    int durationSeconds = 0;
    std::string genre;

    std::string toString() const {
        std::ostringstream oss;
        oss << title << " -- " << artist << " (" << album << ", "
            << durationSeconds << "s, " << genre << ")";
        return oss.str();
    }
};

// Simulates a "real" database of songs sitting behind slow storage.
// A handful of well-known songs are seeded for flavor; the rest are
// generated synthetically so the dataset can be scaled to thousands of
// entries without any copyright concerns (no real lyric text is ever
// stored -- only metadata, and only for the seeded subset is it "real").
class SongDatabase {
public:
    explicit SongDatabase(size_t totalSongs, int simulatedLatencyMs = 30)
        : simulatedLatencyMs_(simulatedLatencyMs) {
        seedRealSongs();
        generateSyntheticSongs(totalSongs);
    }

    size_t size() const { return songs_.size(); }

    // Simulates a slow lookup (e.g. disk I/O / network round-trip to a
    // real database) via an artificial sleep. This is what makes the
    // cache's speedup measurable at small scale -- see README for why
    // this is necessary on a laptop-sized dataset.
    SongMetadata fetch(int songId) const {
        std::this_thread::sleep_for(std::chrono::milliseconds(simulatedLatencyMs_));
        return songs_.at(songId % songs_.size());
    }

    int idAt(size_t index) const {
        return static_cast<int>(index % songs_.size());
    }

private:
    void seedRealSongs() {
        // A small set of real, publicly known song metadata (titles/artists
        // only -- no lyrics). These act as the "popular hits" tier.
        songs_.push_back({0, "Let It Happen", "Tame Impala", "Currents", 466, "Psychedelic Rock"});
        songs_.push_back({1, "The Less I Know the Better", "Tame Impala", "Currents", 218, "Psychedelic Rock"});
        songs_.push_back({2, "Feels Like We Only Go Backwards", "Tame Impala", "Lonerism", 275, "Psychedelic Rock"});
        songs_.push_back({3, "Blinding Lights", "The Weeknd", "After Hours", 200, "Synth-pop"});
        songs_.push_back({4, "As It Was", "Harry Styles", "Harry's House", 167, "Pop"});
    }

    void generateSyntheticSongs(size_t totalSongs) {
        static const char* genres[] = {"Rock", "Pop", "Hip-Hop", "Jazz", "Electronic", "Classical", "Country"};
        int nextId = static_cast<int>(songs_.size());
        while (songs_.size() < totalSongs) {
            SongMetadata s;
            s.id = nextId;
            s.title = "Song #" + std::to_string(nextId);
            s.artist = "Artist #" + std::to_string(nextId % 500); // some artists have many songs
            s.album = "Album #" + std::to_string(nextId % 1200);
            s.durationSeconds = 120 + (nextId % 240);
            s.genre = genres[nextId % 7];
            songs_.push_back(s);
            ++nextId;
        }
    }

    std::vector<SongMetadata> songs_;
    int simulatedLatencyMs_;
};

#endif // SONG_DATABASE_H
