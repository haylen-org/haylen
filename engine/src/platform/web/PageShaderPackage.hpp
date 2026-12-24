#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/io/Package.hpp"

namespace haylen::platform::web {

// The shader packages of 3D of the SDK of the web for one graphics API, as the folder `haylen-shaders` of a package. The index file, which `PageShaders` of the tooling writes, holds the header and the index of every package but the one of the renderer itself, so whatever a call asks before a frame answers from it, and names the file with the code of each package: one for each surface shader of the engine and one for all others, which download when their code is asked for. Every question about a package fails as `io::PackageReader::Waiting` until the index arrived.
class PageShaderPackage final : public io::Package {
  public:
    // Bytes of a package that the file with its code holds.
    struct Range {
        std::uint64_t start = 0;
        std::uint64_t size = 0;
    };

    // Where a package lies: its size, its ranges, which follow each other in the file with its code from the offset on and hold only the code of the graphics API, and its header and index in the index file, whose size is 0 for a package whose index comes with its code.
    struct Entry {
        std::string file;
        std::string version;
        std::uint64_t offset = 0;
        std::uint64_t size = 0;
        std::vector<Range> ranges;
        std::uint64_t headOffset = 0;
        std::uint64_t headSize = 0;
    };

    explicit PageShaderPackage(std::string_view api) : indexFile(getIndexFile(api)) {}

    // The index file of the packages for the graphics API of the name, next to the runtime script.
    [[nodiscard]] static std::string getIndexFile(std::string_view api);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen-shaders";
    }

    // Until the index arrived, every shader package may exist.
    [[nodiscard]] bool exists(std::string_view path) const override;
    [[nodiscard]] std::uint64_t getFileSize(std::string_view path) const override;
    [[nodiscard]] std::unique_ptr<io::PackageReader> openReader(std::string_view path) const override;
    [[nodiscard]] std::vector<std::string> list(std::string_view directory) const override;

  private:
    // The packages of the index by their paths. Throws `io::PackageReader::Waiting` while the index is on its way and `std::runtime_error` when it did not download or is damaged.
    [[nodiscard]] const std::map<std::string, Entry, std::less<>>& getEntries() const;
    [[nodiscard]] const Entry& find(std::string_view path) const;
    [[nodiscard]] std::map<std::string, Entry, std::less<>> readIndex() const;

    std::string indexFile;
    mutable std::optional<std::map<std::string, Entry, std::less<>>> entries;
};

} // namespace haylen::platform::web
