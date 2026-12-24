#include "gpu/metal/LibraryCache.hpp"

#include <string>
#include <utility>
#include <vector>

#include "haylen/core/SerialQueue.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::gpu::metal {

std::shared_ptr<LibraryCache::Entry> LibraryCache::find(std::string_view source, bool& added) {
    const std::scoped_lock lock(mutex);
    auto [found, inserted] = entries.try_emplace(std::string(source));
    if (inserted) {
        found->second = std::make_shared<Entry>();
    }

    added = inserted;
    return found->second;
}

std::function<bool()> LibraryCache::prepare(std::string_view source, std::span<const std::byte> precompiled, core::SerialQueue& preparations) {
    bool added = false;
    std::shared_ptr<Entry> entry = find(source, added);

    // clang-format off
    std::function<bool()> ended = [entry] {
        const std::scoped_lock lock(entry->mutex);
        return entry->state == State::Compiled;
    };
    if (!added) {
        return ended;
    }

    preparations.post([metal = device, text = std::string(source), library = std::vector<std::byte>(precompiled.begin(), precompiled.end()), entry = std::move(entry)] {
        compile(metal, text, library, entry, false);
    });
    // clang-format on
    return ended;
}

void LibraryCache::compile(id<MTLDevice> metal, std::string_view source, std::span<const std::byte> precompiled, const std::shared_ptr<Entry>& entry, bool waits) {
    {
        const std::scoped_lock lock(entry->mutex);
        if (entry->state != State::Queued) {
            return;
        }

        entry->state = State::Compiling;
    }

    @autoreleasepool {
        NSError* failure = nil;
        if (!precompiled.empty()) {
            // Metal copies the library, which the caller holds only while the call lasts.
            dispatch_data_t code = dispatch_data_create(precompiled.data(), precompiled.size(), nil, DISPATCH_DATA_DESTRUCTOR_DEFAULT);
            id<MTLLibrary> library = [metal newLibraryWithData:code error:&failure];
            finish(*entry, library, failure, true);
            return;
        }

        NSString* text = [[NSString alloc] initWithBytes:source.data() length:source.size() encoding:NSUTF8StringEncoding];
        if (waits) {
            id<MTLLibrary> library = [metal newLibraryWithSource:text options:nil error:&failure];
            finish(*entry, library, failure, false);
            return;
        }

        // The block keeps the entry, which the cache may let go of before Metal calls back.
        std::shared_ptr<Entry> held = entry;
        [metal newLibraryWithSource:text options:nil completionHandler:^(id<MTLLibrary> library, NSError* made) { platform::BoundaryGuard::run("newLibraryWithSource", [&] { finish(*held, library, made, false); }); }];
    }
}

void LibraryCache::finish(Entry& entry, id<MTLLibrary> library, NSError* failure, bool precompiled) {
    {
        const std::scoped_lock lock(entry.mutex);
        entry.precompiled = precompiled;
        entry.library = library;
        entry.failure = library == nil ? failure : nil;
        entry.state = State::Compiled;
    }

    entry.compiled.notify_all();
}

std::string LibraryCache::describe(const Entry& entry) {
    const std::string reason = entry.failure == nil ? "Metal gave no reason." : entry.failure.localizedDescription.UTF8String;
    return entry.precompiled ? "Metal does not load the library that the build precompiled from it. " + reason : reason;
}

id<MTLLibrary> LibraryCache::acquire(std::string_view source, std::span<const std::byte> precompiled, std::string& error) {
    bool added = false;
    const std::shared_ptr<Entry> entry = find(source, added);
    compile(device, source, precompiled, entry, true);

    std::unique_lock lock(entry->mutex);
    entry->compiled.wait(lock, [&entry] { return entry->state == State::Compiled; });
    if (entry->library != nil) {
        ++entry->users;
        return entry->library;
    }

    error = describe(*entry);
    lock.unlock();

    // A source that failed leaves the cache, so the next attempt compiles it again.
    const std::scoped_lock cacheLock(mutex);
    if (const auto found = entries.find(std::string(source)); found != entries.end() && found->second == entry) {
        entries.erase(found);
    }

    return nil;
}

void LibraryCache::release(id<MTLLibrary> library) {
    const std::scoped_lock lock(mutex);
    for (auto found = entries.begin(); found != entries.end(); ++found) {
        bool unused = false;
        {
            const std::scoped_lock entryLock(found->second->mutex);
            if (found->second->library != library) {
                continue;
            }

            unused = --found->second->users <= 0;
        }

        if (unused) {
            entries.erase(found);
        }

        return;
    }
}

} // namespace haylen::gpu::metal
