#pragma once

#include <memory>
#include <string>
#include <utility>

#include "haylen/io/PackageReader.hpp"

namespace haylen::graphics {

// A video file that the asset `video` hands out: a file of the package that is on the device, which every `Video` of the file holds, so the file stays delivered and its changes reach the videos that play it, or the bytes of the app that `assets::Manager::decode` made it from, which the reader of the file reads for every video of it.
class VideoFile final {
  public:
    explicit VideoFile(std::string file, std::shared_ptr<io::PackageReader> content = nullptr) : path(std::move(file)), reader(std::move(content)) {}

    [[nodiscard]] const std::string& getPath() const noexcept {
        return path;
    }

    // The reader of the bytes of a file from memory or of a converted file, which is empty for a file of the package that plays as it is.
    [[nodiscard]] const std::shared_ptr<io::PackageReader>& getReader() const noexcept {
        return reader;
    }

    // Gives a file of the package the bytes that a converter of `assets::Manager::addConverter` made of it, which its videos read instead of the file, again after every change of the file.
    void setConverted(std::shared_ptr<io::PackageReader> content) noexcept {
        reader = std::move(content);
        converted = true;
    }
    [[nodiscard]] bool isConverted() const noexcept {
        return converted;
    }

  private:
    std::string path;
    std::shared_ptr<io::PackageReader> reader;
    bool converted = false;
};

} // namespace haylen::graphics
