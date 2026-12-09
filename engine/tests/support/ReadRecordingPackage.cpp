#include "support/ReadRecordingPackage.hpp"

#include <utility>

namespace haylen::test {

std::unique_ptr<io::PackageReader> ReadRecordingPackage::openReader(std::string_view path) const {
    {
        std::unique_lock lock(mutex);
        reads.emplace_back(std::string(path), std::this_thread::get_id());
        if (holding && path.starts_with(held)) {
            released.wait_for(lock, kHoldBound, [this] { return !holding; });
        }
    }

    return inner->openReader(path);
}

void ReadRecordingPackage::holdReads(std::string prefix) {
    const std::scoped_lock lock(mutex);
    held = std::move(prefix);
    holding = true;
}

void ReadRecordingPackage::releaseReads() {
    {
        const std::scoped_lock lock(mutex);
        holding = false;
    }

    released.notify_all();
}

std::vector<ReadRecordingPackage::Read> ReadRecordingPackage::getReads() const {
    const std::scoped_lock lock(mutex);
    return reads;
}

} // namespace haylen::test
