#include "support/ReadRecordingPackage.hpp"

namespace haylen::test {

std::unique_ptr<io::PackageReader> ReadRecordingPackage::openReader(std::string_view path) const {
    {
        const std::scoped_lock lock(mutex);
        reads.emplace_back(std::string(path), std::this_thread::get_id());
    }

    return inner->openReader(path);
}

std::vector<ReadRecordingPackage::Read> ReadRecordingPackage::getReads() const {
    const std::scoped_lock lock(mutex);
    return reads;
}

} // namespace haylen::test
