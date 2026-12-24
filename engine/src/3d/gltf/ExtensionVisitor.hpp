#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "3d/gltf/Diagnostics.hpp"
#include "haylen/3d/gltf/Document.hpp"
#include "haylen/3d/gltf/ExtensionDocument.hpp"
#include "haylen/3d/gltf/ExtensionSet.hpp"
#include "haylen/3d/gltf/Limits.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// Hands the data of the extensions that the app and its plugins added to their readers, for the document first and then for the objects of its lists in the alphabetical order of the lists, each followed by the objects inside it, and puts what the readers return in the place of the data.
class ExtensionVisitor final {
  public:
    static void visit(Document& document, const Limits& limits, const ExtensionSet& extensions, const Diagnostics& diagnostics);

  private:
    ExtensionVisitor(Document& value, const Limits& limits, const ExtensionSet& extensions, const Diagnostics& documentDiagnostics);

    void visitDocument();
    void visitAccessors();
    void visitAnimations();
    void visitMaterials();
    void visitMeshes();

    // Visits the objects of a list, whose pointer starts with the prefix. A reader adds buffers and buffer views while the list is walked, so the walk ends with the objects that the file holds.
    template <typename Item> void visitList(std::vector<Item>& items, std::string_view prefix);
    void visitTexture(std::optional<Material::TextureInfo>& texture, const std::string& pointer);

    // Calls the readers for the extensions that `find` returns, which finds them again after each call, since a reader moves the lists that it adds to.
    template <typename Find> void read(Find&& find, const std::string& pointer);

    Document& document;
    const Diagnostics& diagnostics;
    ExtensionDocument target;

    // The added extensions with a reader, in the order that the file uses them.
    std::vector<const ExtensionSet::Entry*> readers;
};

} // namespace haylen::gltf
