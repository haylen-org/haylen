#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>

#include "haylen/io/PackageReader.hpp"
#include "platform/web/PageShaderPackage.hpp"

namespace haylen::platform::web {

// Reads a shader package of `PageShaderPackage`: its header and its index from the index file, and everything else from the file with its code once the page downloaded it, which the first question after a byte past them starts.
class PageShaderReader final : public io::PackageReader {
  public:
    PageShaderReader(std::string index, PageShaderPackage::Entry package) : indexFile(std::move(index)), entry(std::move(package)) {}

    [[nodiscard]] std::uint64_t getSize() const noexcept override {
        return entry.size;
    }

    [[nodiscard]] std::size_t read(std::uint64_t offset, std::span<std::uint8_t> target) override;
    [[nodiscard]] bool isWaiting(std::uint64_t offset) noexcept override;
    [[nodiscard]] bool isRangeWaiting(std::uint64_t offset, std::uint64_t length) noexcept override;

  private:
    // Throws `Waiting` while the file with the code is on its way, and `std::runtime_error` with the reason once it did not come.
    void requireCode(std::uint64_t offset) const;

    // Reads the bytes that lie together at the offset, at least one, and returns how many they were.
    [[nodiscard]] std::size_t readPart(std::uint64_t offset, std::span<std::uint8_t> target) const;

    std::string indexFile;
    PageShaderPackage::Entry entry;
};

} // namespace haylen::platform::web
