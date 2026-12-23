#pragma once

#import <Metal/Metal.h>

#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>

namespace haylen::core {
class SerialQueue;
}

namespace haylen::gpu::metal {

// The Metal libraries of the stages of programs, loaded from the libraries that a shader package holds next to the Metal source of a stage and compiled from the source of every stage without one, such as a shader of the app. The method `prepare` starts making a library on the queue of preparations, which loads a precompiled library there and hands a source to the compiler service of Metal, which compiles the sources side by side and calls back once each library is made, so the queue never waits for a compile. Programs take each library once and share it while one of them uses it. A program made while its library is in the making waits only for what is left, and one whose library has not started yet makes it on the frame thread at once instead of waiting for the queue. Every method may run on any thread.
class LibraryCache final {
  public:
    explicit LibraryCache(id<MTLDevice> metal) : device(metal) {}

    // Starts making the library of the source on the queue of preparations from its precompiled library, or from the source when it has none, unless the cache holds it or makes it already, and returns the check that tells whether the library ended, made or refused.
    [[nodiscard]] std::function<bool()> prepare(std::string_view source, std::span<const std::byte> precompiled, core::SerialQueue& preparations);

    // The library of the source, which the caller uses until it calls `release` with it, or `nil` with the reason in `error` when it does not compile or its precompiled library does not load.
    [[nodiscard]] id<MTLLibrary> acquire(std::string_view source, std::span<const std::byte> precompiled, std::string& error);
    void release(id<MTLLibrary> library);

  private:
    enum class State : unsigned char {
        Queued,
        Compiling,
        Compiled,
    };

    // A library in the cache, with the failure of Metal when it was not made, which `acquire` turns into the reason.
    struct Entry {
        std::mutex mutex;
        std::condition_variable compiled;
        State state = State::Queued;
        bool precompiled = false;
        id<MTLLibrary> library = nil;
        NSError* failure = nil;
        int users = 0;
    };

    // Makes the library of the source of the entry unless another thread took it first. A source compiles at once when `waits` asks for it, and otherwise in the compiler service of Metal, which finishes the entry when it calls back.
    static void compile(id<MTLDevice> metal, std::string_view source, std::span<const std::byte> precompiled, const std::shared_ptr<Entry>& entry, bool waits);
    static void finish(Entry& entry, id<MTLLibrary> library, NSError* failure, bool precompiled);
    [[nodiscard]] static std::string describe(const Entry& entry);

    [[nodiscard]] std::shared_ptr<Entry> find(std::string_view source, bool& added);

    id<MTLDevice> device = nil;
    std::mutex mutex;
    std::unordered_map<std::string, std::shared_ptr<Entry>> entries;
};

} // namespace haylen::gpu::metal
