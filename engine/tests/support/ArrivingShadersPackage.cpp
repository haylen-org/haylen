#include "support/ArrivingShadersPackage.hpp"

#include <array>
#include <cstddef>
#include <span>
#include <stdexcept>

#include "haylen/io/PackageReader.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::test {

// Reads a shader package whose header and index end at `head`, past which the bytes come with the code.
class ArrivingShadersPackage::Reader final : public io::PackageReader {
  public:
    Reader(std::unique_ptr<io::PackageReader> read, std::string package, std::uint64_t headSize, std::shared_ptr<Progress> shared) : inner(std::move(read)), name(std::move(package)), head(headSize), progress(std::move(shared)) {}

    [[nodiscard]] std::uint64_t getSize() const noexcept override {
        return inner->getSize();
    }

    [[nodiscard]] std::size_t read(std::uint64_t offset, std::span<std::uint8_t> target) override {
        if (offset >= head || offset + target.size() > head) {
            const Stage stage = ask();
            if (stage == Stage::Failed) {
                throw std::runtime_error(std::string(kFailure));
            }

            if (stage != Stage::Code) {
                throw Waiting("The code of the shaders of the test is on its way.", offset);
            }
        }

        return inner->read(offset, target);
    }

    [[nodiscard]] bool isWaiting(std::uint64_t offset) noexcept override {
        return offset + kReadyBytes > head && ask() == Stage::Index;
    }

  private:
    Stage ask() {
        const std::scoped_lock lock(progress->mutex);
        progress->asked.insert(name);
        return progress->stage;
    }

    std::unique_ptr<io::PackageReader> inner;
    std::string name;
    std::uint64_t head;
    std::shared_ptr<Progress> progress;
};

void ArrivingShadersPackage::setStage(Stage value) {
    const std::scoped_lock lock(progress->mutex);
    progress->stage = value;
}

std::set<std::string> ArrivingShadersPackage::getAsked() const {
    const std::scoped_lock lock(progress->mutex);
    return progress->asked;
}

void ArrivingShadersPackage::requireIndex(std::string_view path) const {
    const std::scoped_lock lock(progress->mutex);
    if (path.starts_with(io::Path::kShadersDirectory) && progress->stage == Stage::Nothing) {
        throw io::PackageReader::Waiting("The index of the shaders of the test is on its way.", 0);
    }
}

std::uint64_t ArrivingShadersPackage::getFileSize(std::string_view path) const {
    requireIndex(path);
    return inner->getFileSize(path);
}

// The size of the packed index lies in four bytes, lowest first, after the mark and the version of the header.
std::unique_ptr<io::PackageReader> ArrivingShadersPackage::openReader(std::string_view path) const {
    requireIndex(path);
    std::unique_ptr<io::PackageReader> reader = inner->openReader(path);
    if (!path.starts_with(io::Path::kShadersDirectory)) {
        return reader;
    }

    constexpr std::size_t kHeaderSize = 20;
    std::array<std::uint8_t, 4> packed{};
    reader->readExactly(12, packed);
    std::string name(path.substr(io::Path::kShadersDirectory.size() + 1));
    name.resize(name.size() - std::string_view(".shader").size());
    const std::uint64_t head = name == "mesh3d" ? 0 : kHeaderSize + (std::uint64_t{packed[0]} | std::uint64_t{packed[1]} << 8U | std::uint64_t{packed[2]} << 16U | std::uint64_t{packed[3]} << 24U);
    return std::make_unique<Reader>(std::move(reader), std::move(name), head, progress);
}

} // namespace haylen::test
