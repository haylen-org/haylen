#pragma once

#include <array>
#include <cstdint>
#include <unordered_map>

#include "haylen/3d/graphics/DebugView3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"

namespace haylen::graphics {
class Shader;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The materials that a debug view draws surfaces with in place of their own, over the depth that each surface wrote itself, so what the alpha of a surface cuts away stays cut: a copy without light for the base color, and the surface shader `values3d` for the other values. A material keeps its substitute while it stays the same, so a frame that repeats makes none.
class Substitutes3D final {
  public:
    // Whether the debug view draws the surfaces again with substitutes.
    [[nodiscard]] static bool draws(DebugView3D view) noexcept;

    // The substitute of the material on a mesh, whose address holds until `collect`, or nothing for a surface that has no such value or whose shader tells none.
    [[nodiscard]] const Material3D* find(const Material3D& source, const Mesh3D& mesh, DebugView3D view, const graphics::Shader& values, std::uint64_t frame);

    // Lets go of the substitutes that no view drew for a while.
    void collect(std::uint64_t frame);

  private:
    static constexpr std::uint64_t kKeptFrames = 300;

    struct Entry {
        Material3D material;
        std::uint32_t version = 0;
        std::uint64_t frame = 0;
    };

    // The texture of a value with its transform and the numbers that the shader takes it by.
    struct Value {
        const graphics::Texture* texture = nullptr;
        const Material3D::TextureTransform* transform = nullptr;
        std::array<float, 4> settings{};
    };

    [[nodiscard]] static bool hasValue(const Material3D& source, const Mesh3D& mesh, DebugView3D view) noexcept;
    [[nodiscard]] static Value getValue(const Material3D::Options& options, const Mesh3D& mesh, DebugView3D view) noexcept;
    static void copyColor(Material3D& target, const Material3D& source);
    static void copyValue(Material3D& target, const Material3D::Options& options, const Value& value, const graphics::Shader& values);

    std::unordered_map<std::uint64_t, Entry> entries;
};

} // namespace haylen::graphics3d
