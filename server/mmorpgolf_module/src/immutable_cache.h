#pragma once

// Accounted LRU storage. Borrowed immutable values survive until their invocation
// releases its handle; capacity pressure never invalidates a caller's geometry.
#include <cstddef>
#include <list>
#include <memory>
#include <string>
#include <utility>

template <typename Value> class immutable_cache {
public:
    std::shared_ptr<const Value> find(const std::string& key) {
        for (auto it = entries_.begin(); it != entries_.end(); ++it) {
            if (it->key != key) continue;
            entries_.splice(entries_.begin(), entries_, it);
            return entries_.front().value;
        }
        return {};
    }
    std::shared_ptr<const Value> insert(std::string key, Value value,
        const std::size_t allocation_bytes, const std::size_t budget) {
        if (const auto existing = find(key)) return existing;
        // Include conservative list-node, shared control-block and allocator overhead.
        const auto bytes = allocation_bytes + key.capacity() + sizeof(entry) + 128;
        if (bytes < allocation_bytes || bytes > budget) return {};
        while (retained_bytes_ > budget - bytes) {
            auto victim = entries_.end();
            for (auto it = entries_.end(); it != entries_.begin();) {
                --it;
                if (it->value.use_count() == 1) { victim = it; break; }
            }
            if (victim == entries_.end()) return {};
            retained_bytes_ -= victim->bytes;
            entries_.erase(victim);
        }
        auto result = std::make_shared<const Value>(std::move(value));
        entries_.push_front({std::move(key), result, bytes});
        retained_bytes_ += bytes;
        return result;
    }
    std::size_t retained_bytes() const { return retained_bytes_; }
private:
    struct entry {
        std::string key;
        std::shared_ptr<const Value> value;
        std::size_t bytes;
    };
    std::list<entry> entries_;
    std::size_t retained_bytes_ = 0;
};
