#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/io/Package.hpp"

namespace haylen::test {

// A package whose shader packages of 3D come as those of a page do: nothing answers until the index arrived, then every package but `mesh3d` answers from its header and its index, and the code follows when the test lets it, or fails to come. It keeps the names of the packages whose code was asked for.
class ArrivingShadersPackage final : public io::Package {
  public:
    enum class Stage : std::uint8_t {
        Nothing,
        Index,
        Code,
        Failed,
    };

    static constexpr std::string_view kFailure = "The shaders of the test did not download.";

    explicit ArrivingShadersPackage(std::shared_ptr<io::Package> read) : inner(std::move(read)), progress(std::make_shared<Progress>()) {}

    void setStage(Stage value);
    [[nodiscard]] std::set<std::string> getAsked() const;

    [[nodiscard]] std::string_view getName() const noexcept override {
        return inner->getName();
    }
    [[nodiscard]] bool exists(std::string_view path) const override {
        return inner->exists(path);
    }
    [[nodiscard]] std::uint64_t getFileSize(std::string_view path) const override;
    [[nodiscard]] std::unique_ptr<io::PackageReader> openReader(std::string_view path) const override;
    [[nodiscard]] std::vector<std::string> list(std::string_view directory) const override {
        return inner->list(directory);
    }
    [[nodiscard]] std::optional<std::string> getLocation() const override {
        return inner->getLocation();
    }

  private:
    // What the package and its readers share, which the workers of the I/O pool read.
    struct Progress {
        mutable std::mutex mutex;
        Stage stage = Stage::Nothing;
        std::set<std::string> asked;
    };

    class Reader;

    // Throws `io::PackageReader::Waiting` for a shader package while the index has not arrived.
    void requireIndex(std::string_view path) const;

    std::shared_ptr<io::Package> inner;
    std::shared_ptr<Progress> progress;
};

} // namespace haylen::test
