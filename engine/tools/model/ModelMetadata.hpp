#pragma once

#include <string_view>

#include "haylen/core/Json.hpp"

namespace haylen::tools::model {

// Keeps where a glTF file came from and under which license in the packet of metadata of `KHR_xmp_json_ld` that its asset names, in the terms of Dublin Core, so a model keeps them through every preparation and an app reads them from its metadata.
class ModelMetadata final {
  public:
    // Gives the packet of the asset the terms that it lacks: `dc:source`, the origin that the file names in `asset.extras.source`, as many exporters write it, or `source`, the path of the file in the app, `dc:rights`, its license in `asset.extras.license` or its `asset.copyright`, and `dc:creator`, its `asset.extras.author`. A term that the file already has stays as it is, and so does a packet whose context is no object, as the extension asks of it.
    static void write(core::Json& json, std::string_view source);

  private:
    [[nodiscard]] static core::Json& findPacket(core::Json& json);
    [[nodiscard]] static std::string_view findText(const core::Json& object, std::string_view key);
};

} // namespace haylen::tools::model
