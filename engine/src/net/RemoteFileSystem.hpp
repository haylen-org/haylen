#pragma once

#include <cstdint>
#include <memory>
#include <string_view>

#include "haylen/io/PackageProvider.hpp"

namespace haylen::net {

class RemoteFile;
class RemoteFiles;

// The file system of one scheme of the network, `http` or `https`, which opens each address as a `RemoteFile` with the options of the defaults and lends it to the engine. It lives until the engine releases it, which may come after the plugin that mounted it stopped.
class RemoteFileSystem final : public io::PackageProvider {
  public:
    // Makes the file system and returns its client, which the receiver releases once.
    [[nodiscard]] static io::PackageClient lend(std::shared_ptr<RemoteFiles> files);

    void list(std::string_view directory, HaylenSink files) override;
    [[nodiscard]] bool exists(std::string_view path) override;
    [[nodiscard]] std::uint64_t getSize(std::string_view path) override;
    [[nodiscard]] io::PackageReaderClient open(std::string_view path) override;
    void release() noexcept override;

  private:
    explicit RemoteFileSystem(std::shared_ptr<RemoteFiles> value) noexcept;

    [[nodiscard]] std::shared_ptr<RemoteFile> openFile(std::string_view path) const;

    std::shared_ptr<RemoteFiles> remote;
};

} // namespace haylen::net
