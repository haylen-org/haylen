#pragma once

#include <memory>

#include "haylen/core/Connection.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::gltf {

// The function that reads the data of a glTF extension after every read of a document, held through the owner of the extension so it never keeps that owner alive.
struct GltfExtensionReader3D {
    // The function, or null for an extension without one.
    std::shared_ptr<lua::Owners::Function> function;

    // The connection of the extension, which the reader ends with.
    haylen::core::Connection extension;

    // The reader of the name before this one, which reads again when the code of a hot reload that added this one fails.
    std::shared_ptr<const GltfExtensionReader3D> previous;
};

} // namespace haylen::lua::gltf
