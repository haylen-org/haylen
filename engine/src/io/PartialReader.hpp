#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "haylen/io/PackageReader.hpp"

namespace haylen::io {

// Reads the parts of a file that memory holds at their places in the file, for a file that the device needs only in part, and fails for a byte of any other part.
class PartialReader final : public PackageReader {
  public:
    struct Part {
        std::uint64_t offset = 0;
        std::vector<std::uint8_t> bytes{};
    };

    // Takes the parts in the order of their offsets, none of which reaches into the next one.
    PartialReader(std::uint64_t fileSize, std::vector<Part> held) noexcept : size(fileSize), parts(std::move(held)) {}

    [[nodiscard]] std::uint64_t getSize() const noexcept override {
        return size;
    }
    [[nodiscard]] std::size_t read(std::uint64_t offset, std::span<std::uint8_t> target) override;

  private:
    std::uint64_t size;
    std::vector<Part> parts;
};

} // namespace haylen::io
