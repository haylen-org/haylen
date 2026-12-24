#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/io/Package.hpp"
#include "haylen/io/PackageReader.hpp"

// The entry point libFuzzer calls with each input it generates, which opens as the zip archive of a package whose every file reads. The archive and its files may only fail with the error of a package that is damaged, and the ranges of a file hold the same bytes in whichever order they read.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    std::unique_ptr<haylen::io::Package> package;
    try {
        package = haylen::io::Package::openZip(std::vector<std::uint8_t>(data, data + size), "fuzz.zip");
    } catch (const std::runtime_error&) {
        return 0;
    }

    // The entries of an archive may share their compressed bytes, so all of them together read a bounded number of bytes.
    std::uint64_t left = std::uint64_t{1} << 20;
    for (const std::string& path : package->list("")) {
        try {
            const std::uint64_t length = std::min(package->getFileSize(path), left);
            left -= length;
            const std::vector<std::uint8_t> bytes = package->readRange(path, 0, static_cast<std::size_t>(length));
            const std::unique_ptr<haylen::io::PackageReader> reader = package->openReader(path);
            const std::vector<std::uint8_t> end = reader->readRange(length / 2, length - (length / 2));
            const std::vector<std::uint8_t> start = reader->readRange(0, length / 2);
            if (!std::ranges::equal(start, std::span(bytes).first(start.size())) || !std::ranges::equal(end, std::span(bytes).subspan(start.size()))) {
                std::abort();
            }
        } catch (const std::runtime_error&) {}
    }

    return 0;
}
