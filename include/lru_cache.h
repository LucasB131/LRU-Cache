#ifndef LRU_CACHE_H
#define LRU_CACHE_H

#include <unordered_map>
#include <stdexcept>
#include <optional>

// A basic (non-thread-safe) LRU cache.
//
// Backed by a hash map (for O(1) key lookup) plus an intrusive doubly
// linked list (for O(1) reordering / eviction of the least-recently-used
// entry). This mirrors the classic "LRU Cache" interview problem
// (LeetCode 146), extended with a value type template parameter.
template <typename Key, typename Value>
class LRUCache {
public:
    explicit LRUCache(size_t capacity) : capacity_(capacity) {
        if (capacity_ == 0) {
            throw std::invalid_argument("LRUCache capacity must be > 0");
        }
        // Dummy head/tail sentinel nodes simplify insertion/removal logic
        // (no null-checks needed at the boundaries of the list).
        head_ = new Node();
        tail_ = new Node();
        head_->next = tail_;
        tail_->prev = head_;
    }

    ~LRUCache() {
        Node* current = head_;
        while (current != nullptr) {
            Node* next = current->next;
            delete current;
            current = next;
        }
    }

    // Non-copyable: this class owns raw pointers to a linked list.
    LRUCache(const LRUCache&) = delete;
    LRUCache& operator=(const LRUCache&) = delete;

    // Returns the value for `key` if present, and marks it as
    // most-recently-used. Returns std::nullopt on a cache miss.
    std::optional<Value> get(const Key& key) {
        auto it = map_.find(key);
        if (it == map_.end()) {
            ++misses_;
            return std::nullopt;
        }
        ++hits_;
        Node* node = it->second;
        moveToFront(node);
        return node->value;
    }

    // Inserts or updates the value for `key`, marking it as
    // most-recently-used. Evicts the least-recently-used entry if the
    // cache is at capacity and this is a new key.
    void put(const Key& key, const Value& value) {
        auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->value = value;
            moveToFront(it->second);
            return;
        }

        if (map_.size() >= capacity_) {
            evictLeastRecentlyUsed();
        }

        Node* node = new Node{key, value, nullptr, nullptr};
        insertAtFront(node);
        map_[key] = node;
    }

    size_t size() const { return map_.size(); }
    size_t capacity() const { return capacity_; }

    // Stats, useful for benchmarking cache effectiveness.
    size_t hitCount() const { return hits_; }
    size_t missCount() const { return misses_; }
    double hitRate() const {
        size_t total = hits_ + misses_;
        return total == 0 ? 0.0 : static_cast<double>(hits_) / total;
    }

private:
    struct Node {
        Key key{};
        Value value{};
        Node* prev = nullptr;
        Node* next = nullptr;
    };

    void insertAtFront(Node* node) {
        node->next = head_->next;
        node->prev = head_;
        head_->next->prev = node;
        head_->next = node;
    }

    void removeNode(Node* node) {
        node->prev->next = node->next;
        node->next->prev = node->prev;
    }

    void moveToFront(Node* node) {
        removeNode(node);
        insertAtFront(node);
    }

    void evictLeastRecentlyUsed() {
        Node* lru = tail_->prev;
        if (lru == head_) return; // empty list guard
        removeNode(lru);
        map_.erase(lru->key);
        delete lru;
    }

    size_t capacity_;
    std::unordered_map<Key, Node*> map_;
    Node* head_; // head_->next is most-recently-used
    Node* tail_; // tail_->prev is least-recently-used
    size_t hits_ = 0;
    size_t misses_ = 0;
};

#endif // LRU_CACHE_H
