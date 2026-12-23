#include "support/BenchmarkAllocations.hpp"

#include <cstdlib>
#include <new>

namespace haylen::bench {

thread_local bool BenchmarkAllocations::counting = false;
thread_local std::uint64_t BenchmarkAllocations::count = 0;
thread_local std::uint64_t BenchmarkAllocations::bytes = 0;

void BenchmarkAllocations::reset() noexcept {
    count = 0;
    bytes = 0;
}

void BenchmarkAllocations::resume() noexcept {
    counting = true;
}

void BenchmarkAllocations::pause() noexcept {
    counting = false;
}

std::uint64_t BenchmarkAllocations::getCount() noexcept {
    return count;
}

std::uint64_t BenchmarkAllocations::getBytes() noexcept {
    return bytes;
}

void BenchmarkAllocations::record(std::size_t size) noexcept {
    if (counting) {
        ++count;
        bytes += size;
    }
}

} // namespace haylen::bench

// The standard names the replaceable allocation functions, so the benchmarks replace them here, and they only forward to the counter and to `malloc` and `free`. The array and nothrow forms are replaced too, since a sanitizer that replaces the forms a program leaves out would free its own allocations with the `free` of these, while the aligned forms keep their own pair.
void* operator new(std::size_t size) {
    haylen::bench::BenchmarkAllocations::record(size);

    if (void* memory = std::malloc(size == 0 ? 1 : size)) {
        return memory;
    }

    throw std::bad_alloc();
}

void* operator new[](std::size_t size) {
    return operator new(size);
}

void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    haylen::bench::BenchmarkAllocations::record(size);
    return std::malloc(size == 0 ? 1 : size);
}

void* operator new[](std::size_t size, const std::nothrow_t& tag) noexcept {
    return operator new(size, tag);
}

void operator delete(void* memory) noexcept {
    std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept {
    std::free(memory);
}

void operator delete[](void* memory) noexcept {
    std::free(memory);
}

void operator delete[](void* memory, std::size_t) noexcept {
    std::free(memory);
}

void operator delete(void* memory, const std::nothrow_t&) noexcept {
    std::free(memory);
}

void operator delete[](void* memory, const std::nothrow_t&) noexcept {
    std::free(memory);
}
