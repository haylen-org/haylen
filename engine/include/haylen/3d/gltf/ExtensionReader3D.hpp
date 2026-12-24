#pragma once

#include <optional>
#include <string_view>

#include "haylen/core/Json.hpp"

namespace haylen::gltf {

class ExtensionDocument3D;

// Reads the data of an extension that the engine does not know in every file that uses it, once the buffers of the file are loaded and decoded and before the reader checks the data of the accessors. Several files read at once call it from several threads, so it keeps no state of a file.
class ExtensionReader3D {
  public:
    // One use of the extension by an object of the file, which the JSON pointer names, such as `/meshes/0/primitives/1`, or nothing for the document itself.
    struct Use {
        std::string_view extension;
        std::string_view pointer;
        const core::Json& data;
    };

    virtual ~ExtensionReader3D() = default;

    ExtensionReader3D(const ExtensionReader3D&) = delete;
    ExtensionReader3D& operator=(const ExtensionReader3D&) = delete;

    // Returns the value that takes the place of the data in the document, or nothing to keep the data. A reader that throws fails the read of the file with its sentence.
    [[nodiscard]] virtual std::optional<core::Json> read(const Use& use, ExtensionDocument3D& document) const = 0;

  protected:
    ExtensionReader3D() = default;
};

} // namespace haylen::gltf
