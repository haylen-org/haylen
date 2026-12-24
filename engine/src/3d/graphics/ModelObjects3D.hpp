#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/3d/nodes/BehaviorReference3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"

namespace haylen::gltf {
struct GltfDocument3D;
}

namespace haylen::graphics3d {

// The properties of the object model of a glTF file that never change while a copy of the model lives: the references to its objects, the lengths of its lists, and the version and the extensions of the file, which a behavior graph reads to find its way through the file.
class ModelObjects3D final {
  public:
    // The indices that a pointer holds, such as the mesh and the primitive of `/meshes/0/primitives/1`.
    using Indices = std::array<std::size_t, 2>;

    // The value of the pointer, or none for a pointer that names no such property and for one that the file leaves out, such as the parent of a root.
    [[nodiscard]] static std::optional<nodes3d::BehaviorValue3D> find(const gltf::GltfDocument3D& document, std::string_view pointer);

    // Whether a pointer follows a pattern whose `#` stands for an index, such as `/nodes/#/translation`, with the indices that it holds, each written without leading zeros.
    [[nodiscard]] static bool matches(std::string_view pointer, std::string_view pattern, Indices& indices) noexcept;

  private:
    using Value = nodes3d::BehaviorValue3D;
    using Kind = nodes3d::BehaviorReference3D::Kind;

    // A list of objects of the file with its pointer.
    struct List {
        std::string_view pointer{};
        Kind kind = Kind::None;
        std::size_t length = 0;
    };

    [[nodiscard]] static std::optional<Value> findInLists(const gltf::GltfDocument3D& document, std::string_view pointer);
    [[nodiscard]] static std::optional<Value> findInNode(const gltf::GltfDocument3D& document, std::string_view pointer);
    [[nodiscard]] static std::optional<Value> findInMesh(const gltf::GltfDocument3D& document, std::string_view pointer);
    [[nodiscard]] static std::optional<Value> findInScene(const gltf::GltfDocument3D& document, std::string_view pointer);
    [[nodiscard]] static std::optional<Value> findInSkin(const gltf::GltfDocument3D& document, std::string_view pointer);
    [[nodiscard]] static std::optional<Value> findInAsset(const gltf::GltfDocument3D& document, std::string_view pointer);

    [[nodiscard]] static Value count(std::size_t length) noexcept;

    // A reference to an object, or none without an index.
    [[nodiscard]] static std::optional<Value> refer(Kind kind, std::optional<std::size_t> index) noexcept;

    // The length of a list of nodes that an object holds or a reference to one of them, by what follows the pointer of the list.
    [[nodiscard]] static std::optional<Value> findNode(std::span<const std::size_t> nodes, std::string_view rest);
};

} // namespace haylen::graphics3d
