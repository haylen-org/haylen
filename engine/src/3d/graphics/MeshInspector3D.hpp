#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <string_view>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/debug/Inspector.hpp"
#include "haylen/debug/PropertyInspector.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics3d {

// Lists what the inspector shows of the mesh of an instance, its counts, its attributes with how they lie in the vertex buffers, its submeshes and its levels of detail, and lists and edits its materials: their options, the uniforms of their surface shader and the textures they read.
class MeshInspector3D final {
  public:
    // The keys that a path takes from an instance to its mesh and to its materials.
    static constexpr std::string_view kMesh = "mesh";
    static constexpr std::string_view kMaterials = "materials";

    // The inspector lists the options of materials through their type in the registry of the engine.
    explicit MeshInspector3D(const core::TypeDescriptor& materialType) noexcept : material(materialType) {}

    // Adds the two entries that lead to the mesh and to the materials.
    static void addEntries(const Mesh3D& mesh, std::span<const Material3D> materials, debug::Inspector::Writer& entries);

    // Lists the values under a path from an instance that starts with `kMesh` or `kMaterials`. Returns `false` for a path that leads nowhere.
    [[nodiscard]] bool list(const Mesh3D& mesh, std::span<const Material3D> materials, std::span<const std::string> path, debug::Inspector::Listing& listing);

    // Sets the option or the uniform of a material at a path that starts with `kMaterials`, and returns `false` for a path that leads to neither. Throws `std::invalid_argument` for a text that the value cannot take.
    [[nodiscard]] bool set(std::span<const Material3D> materials, std::span<const std::string> path, std::string_view text) const;

  private:
    static constexpr std::string_view kAttributes = "attributes";
    static constexpr std::string_view kSubmeshes = "submeshes";
    static constexpr std::string_view kLevels = "levels";
    static constexpr std::string_view kTextures = "textures";
    static constexpr std::string_view kUniforms = "uniforms";

    static void addCount(debug::Inspector::Writer& entries, std::string_view key, std::size_t count);
    static void addFlag(debug::Inspector::Writer& entries, std::string_view key, bool value);
    static void addText(debug::Inspector::Writer& entries, std::string_view key, std::string_view text);
    static debug::Inspector::Entry& addNumbered(debug::Inspector::Writer& entries, std::size_t place, std::string_view type, bool expandable);

    static void listMesh(const Mesh3D& mesh, debug::Inspector::Writer& entries);
    static void listAttributes(const Mesh3D& mesh, debug::Inspector::Writer& entries);
    static void listSubmeshes(const Mesh3D& mesh, debug::Inspector::Writer& entries);
    static void listLevels(const Mesh3D& mesh, debug::Inspector::Writer& entries);
    static void listMaterials(std::span<const Material3D> materials, debug::Inspector::Writer& entries);
    static void listTextures(const Material3D& shown, debug::Inspector::Writer& entries);
    static void addTexture(debug::Inspector::Writer& entries, std::string_view key, const graphics::Texture& texture);
    static void listUniforms(const Material3D& shown, debug::Inspector::Writer& entries);
    static void setUniform(Material3D& shown, const graphics::Shader::Uniform& uniform, std::string_view text);

    // Whether every material of the shader sets the uniform for itself, which it does unless the uniform reads the parameters that all of them share.
    [[nodiscard]] static bool isOwn(const graphics::Shader& shader, const graphics::Shader::Uniform& uniform);
    [[nodiscard]] static bool isColor(const graphics::Shader& shader, const graphics::Shader::Uniform& uniform);

    // The type that the inspector shows a uniform as, or an empty name for one that it does not edit, an array or a matrix.
    [[nodiscard]] static std::string_view getTypeName(const graphics::Shader& shader, const graphics::Shader::Uniform& uniform);

    // The place in a list that a key counting from 1 names, or the size of the list for a key that names none.
    [[nodiscard]] static std::size_t readPlace(std::string_view key, std::size_t size) noexcept;

    const core::TypeDescriptor& material;
    debug::PropertyInspector properties;
};

} // namespace haylen::graphics3d
