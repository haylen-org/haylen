#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/io/FilesProvider.hpp"
#include "haylen/io/PackageClient.hpp"
#include "haylen/io/PackageProvider.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::io {

class Package;

// The provider of `haylen.io.Files`, which reads the package that an engine plays, with its mounts and its file systems, for plugins and language runtimes on any thread.
class FilesService final : public FilesProvider {
  public:
    explicit FilesService(const Package& files) noexcept;

    [[nodiscard]] bool exists(std::string_view path) override;
    [[nodiscard]] std::uint64_t getSize(std::string_view path) override;
    [[nodiscard]] PackageReaderClient open(std::string_view path) override;
    void list(std::string_view folder, HaylenSink files) override;
    [[nodiscard]] PackageClient getPackage() override;

  private:
    // The whole package by the paths from its root, which lasts as long as the service.
    class Root final : public PackageProvider {
      public:
        explicit Root(const Package& files) noexcept : package(files) {}

        void list(std::string_view directory, HaylenSink files) override;
        [[nodiscard]] bool exists(std::string_view path) override;
        [[nodiscard]] std::uint64_t getSize(std::string_view path) override;
        [[nodiscard]] PackageReaderClient open(std::string_view path) override;
        void release() noexcept override {}

      private:
        const Package& package;
    };

    // Runs a read of the package and tells the failures that a caller acts on from the others by their results.
    template <typename Read> [[nodiscard]] static auto answer(const Read& read);

    static void write(const std::vector<std::string>& paths, HaylenSink files);

    // Throws the result `notFound` for a path of the package without a file. The file system of an address tells about its files itself.
    static void requireFile(const Package& package, std::string_view located);

    const Package& package;
    Root root;
};

} // namespace haylen::io
