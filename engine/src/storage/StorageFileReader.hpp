#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>

#include "haylen/io/PackageReader.hpp"

namespace haylen::content {
class StoreFile;
}

namespace haylen::storage {

// Reads a file of the user storage in ranges, from several threads at once. The reader keeps the file that it opened: a write of the storage puts another file in its place and a removal takes only its name, so the reader goes on with the bytes that were there. Only code that shortens the file in its place makes a read fail.
class StorageFileReader final : public io::PackageReader {
  public:
    // Messages name the file by its path in the storage, never by the folder of the user.
    StorageFileReader(const std::filesystem::path& file, std::string storagePath);
    ~StorageFileReader() override;

    [[nodiscard]] std::uint64_t getSize() const noexcept override {
        return size;
    }
    [[nodiscard]] std::size_t read(std::uint64_t offset, std::span<std::uint8_t> target) override;

  private:
    std::string name;
    std::unique_ptr<content::StoreFile> stored;
    std::uint64_t size = 0;
};

} // namespace haylen::storage
