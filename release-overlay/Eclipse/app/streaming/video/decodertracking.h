#pragma once
#include <cstdint>
#include <cstddef>
#include <map>

namespace eclipse {
template<class Timing, std::size_t Capacity = 32>
class FrameTracker {
    static_assert(Capacity > 0, "capacity must be positive");
    std::map<int64_t, Timing> entries;
public:
    void clear() { entries.clear(); }
    std::size_t size() const { return entries.size(); }
    void insert(int64_t id, const Timing& timing) {
        if (entries.size() >= Capacity) entries.erase(entries.begin());
        entries.emplace(id, timing);
    }
    bool take(int64_t id, Timing& result) {
        auto it = entries.find(id);
        if (it == entries.end()) return false;
        result = it->second;
        entries.erase(it);
        return true;
    }
};
inline bool latencyDelta(uint64_t start, uint64_t end, uint64_t& delta) {
    if (start == 0 || end < start) return false;
    delta = end - start;
    return true;
}
}
