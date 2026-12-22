#pragma once

#include <cstdint>
#include <memory>

#include "haylen/io/PackageReader.hpp"
#include "haylen/io/PackageReaderProvider.hpp"

namespace haylen::io {

// A file of the package lent through `haylen.io.PackageReader` to the one who receives it, such as the decoder of video files of a platform, which keeps the reader alive until the receiver releases it.
class LentPackageReader final : public PackageReaderProvider {
  public:
    // Lends the reader and returns the client of the lent object, which the receiver releases once.
    [[nodiscard]] static PackageReaderClient lend(std::shared_ptr<PackageReader> reader);

    [[nodiscard]] std::uint64_t getSize() noexcept override;
    [[nodiscard]] std::uint64_t read(std::uint64_t offset, varn_dataview* target) override;
    [[nodiscard]] bool isWaiting(std::uint64_t offset) noexcept override;
    void release() noexcept override;

  private:
    explicit LentPackageReader(std::shared_ptr<PackageReader> lent) noexcept;

    std::shared_ptr<PackageReader> reader;
};

} // namespace haylen::io
