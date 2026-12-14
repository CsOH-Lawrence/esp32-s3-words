#pragma once
#include <atomic>
#include <cstdint>
namespace vocab {
// Mutations are serialized by NetGuard; readers only need an atomic snapshot.
class RequestGeneration {
public:
    uint32_t next() { auto n = ++value_; if (!n) n = ++value_; return n; }
    bool current(uint32_t token) const { return token && value_.load() == token; }
private:
    std::atomic<uint32_t> value_{0};
};
}
