#pragma once

#include <memory>

#include "runtime/Owners.hpp"

namespace haylen::lua::gltf {

// The function that reads the data of a glTF extension after every read of a document, held through the owner of the extension so it never keeps that owner alive.
struct ExtensionReader {
    std::shared_ptr<lua::Owners::Function> function;
};

} // namespace haylen::lua::gltf
