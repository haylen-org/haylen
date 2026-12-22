#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/io/PackageReader.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::io {

// A file of the package that reaches its reader through `haylen.io.PackageReader`, such as the file that the decoder of video files of a platform opens, which releases the reader as it ends.
class ContractPackageReader final : public PackageReader {
  public:
    explicit ContractPackageReader(PackageReaderClient file) noexcept;
    ~ContractPackageReader() override;

    ContractPackageReader(const ContractPackageReader&) = delete;
    ContractPackageReader& operator=(const ContractPackageReader&) = delete;

    [[nodiscard]] std::uint64_t getSize() const noexcept override;
    [[nodiscard]] std::size_t read(std::uint64_t offset, std::span<std::uint8_t> target) override;
    [[nodiscard]] bool isWaiting(std::uint64_t offset) noexcept override;

  private:
    PackageReaderClient client;
};

} // namespace haylen::io
