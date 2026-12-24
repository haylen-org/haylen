#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/OwnedList.hpp"
#include "haylen/graphics/VectorFormat.hpp"
#include "haylen/graphics/VectorImage.hpp"

namespace haylen::graphics {

// The formats of vector images, which the graphics plugin provides as the source-only service `haylen.graphics.VectorImages`, and to plugins of any language as the registry `haylen.graphics.VectorFormats` of the contract, and which every vector image that the engine reads goes through: the `vectorImage` asset type, the pictures and icons of the UI and `graphics.newVectorImage`. It holds from the start the reader of SVG documents of the engine, and `add` adds the format of a plugin, which a file that it recognizes opens through before the formats added earlier, the format added last first, so a plugin also takes the place of the reader of SVG. A plugin whose files load as `vectorImage` by their extension also adds that extension with `assets::Manager::addExtensions`. Any thread may open a file while the frame thread adds a format.
class VectorFormats final {
  public:
    static constexpr std::string_view kService = "haylen.graphics.VectorImages";

    VectorFormats();

    VectorFormats(const VectorFormats&) = delete;
    VectorFormats& operator=(const VectorFormats&) = delete;

    // Adds a format until its owner ends or the connection is disconnected, while the images that it read stay. Throws `std::invalid_argument` for a format without extensions or with an extension that does not start with a dot.
    core::Connection add(std::shared_ptr<const VectorFormat> format, core::Lifetime owner);

    // Reads a file through the format that recognizes it. Throws `std::runtime_error` when no format does, when the file does not read or when its picture has no size, with the name of the file in the message when the bytes come from one.
    [[nodiscard]] VectorImage open(std::span<const std::uint8_t> encoded, std::string_view file = {}) const;

    // The extensions of the formats, each once, those of the formats added last first.
    [[nodiscard]] std::vector<std::string> getExtensions() const;

  private:
    core::OwnedList<const VectorFormat> formats;
};

} // namespace haylen::graphics
