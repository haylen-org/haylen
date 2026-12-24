#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "3d/graphics/TraceMesh3D.hpp"
#include "3d/graphics/TraceTextures3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The records of the materials that the paths of `haylen/3d/pathmaterial3d.glsl` read, one after the other, with the textures that they name by the layers of one array. The record 0 is the one of every surface that no path meets.
class TraceMaterials3D final {
  public:
    using Words = TraceMesh3D::Words;

    // The vectors of a record: the numbers of the standard surface, those of its layers with the rows of its maps, its kind, and the layers of its textures after the base color.
    static constexpr std::size_t kVectors = 94;

    // Whether paths follow the light of the material: a surface of the engine that covers what lies behind it by its alpha, tested by the depth of its view as every surface is by default. A surface shader, a surface that shows no light of its world, and one that blends, tests or writes in ways of its own draw as they do in every view.
    [[nodiscard]] static bool traces(const Material3D& material) noexcept;

    // Starts again with the record 0 alone.
    void clear();

    // Adds the record of a material, which is the one of a surface that no path meets for a material that `traces` leaves out. A texture projected along the world counts from the start, the place of the origin of the world as `WorldPattern3D::wrap` gives it.
    void add(const Material3D& material, math::Vec3 start);

    [[nodiscard]] const std::vector<Words>& getRecords() const noexcept {
        return records;
    }
    [[nodiscard]] const std::vector<TraceTextures3D::Source>& getSources() const noexcept {
        return sources;
    }

  private:
    using Row = std::array<float, 4>;

    // The flags of the kind of a record, as `pathmaterial3d.glsl` names them.
    static constexpr std::uint32_t kUnlit = 1;
    static constexpr std::uint32_t kDoubleSided = 2;
    static constexpr std::uint32_t kFlat = 4;
    static constexpr std::uint32_t kVolume = 8;
    static constexpr std::uint32_t kFrontShadows = 16;
    static constexpr std::uint32_t kBackShadows = 32;
    static constexpr std::uint32_t kLeftOut = 64;

    // The places in `Material3D::getMaps` of the maps that no path reads: the height, the light, the thickness, the bumps, the displacement, the ramp of a toon surface, and the direction and the shadows of the baked light.
    static constexpr std::array<std::size_t, 8> kUnreadMaps{15, 18, 20, 22, 23, 24, 27, 28};

    [[nodiscard]] static std::uint32_t getFlags(const Material3D::Options& options) noexcept;

    // The code of the wraps of a texture, which the fourth number of the second row of its transform adds to its set of texture coordinates. A border clamps.
    [[nodiscard]] static float getWraps(graphics::Texture::Wrap wrapU, graphics::Texture::Wrap wrapV) noexcept;
    [[nodiscard]] static Words pack(const Row& row) noexcept;

    // The layer of the texture, or -1 without one.
    [[nodiscard]] float findLayer(const graphics::Texture& texture, int layer, TraceTextures3D::Content content);

    std::vector<Words> records;
    std::vector<TraceTextures3D::Source> sources;
};

} // namespace haylen::graphics3d
