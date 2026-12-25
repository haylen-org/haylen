#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "3d/graphics/DecalAtlas3D.hpp"
#include "3d/graphics/LightClusters3D.hpp"
#include "3d/graphics/LightProbeGrids3D.hpp"
#include "3d/graphics/LightRecord3D.hpp"
#include "3d/graphics/ReflectionProbes3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ViewFog3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/RenderSettings3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/3d/lighting/LightProfile3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Chooses the lights, the decals, the probes and the volumes of fog that a view takes, and writes their records, their profiles and their clusters.
class ViewLights3D final {
  public:
    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        DecalAtlas3D& decalAtlas;
        ReflectionProbes3D& reflectionProbes;
        LightProbeGrids3D& lightProbeGrids;
        const ViewFog3D& viewFog;
    };

    explicit ViewLights3D(const Parts& parts) noexcept : shared(parts.shared), decalAtlas(parts.decalAtlas), reflectionProbes(parts.reflectionProbes), lightProbeGrids(parts.lightProbeGrids), viewFog(parts.viewFog) {}

    // The channel of the occlusion image that a light takes, or 0 for a light without one.
    [[nodiscard]] static int getChannel(const LightRecord3D& record) noexcept;
    void loadClusters();
    void loadLtcTable();
    void chooseDecals(ViewState3D& view) const;
    void requestDecalLayers(ViewState3D& view);
    void chooseProbes(ViewState3D& view) const;
    void chooseFogVolumes(ViewState3D& view) const;
    void requestProbes(ViewState3D& view);
    void requestCookieLayers(ViewState3D& view);
    void writeLights(ViewState3D& view, std::size_t taken) const;
    void prepareLightCulling(ViewState3D& view);
    void buildClusters(ViewState3D& view, std::size_t globals, std::size_t taken) const;
    void prepareLightBuffers(ViewState3D& view);
    void prepareClusters(ViewState3D& view);
    [[nodiscard]] static math::Vec3 turnIntoView(const math::Mat4& view, math::Vec3 vector, float w) noexcept;

    [[nodiscard]] const std::vector<float>& getLtcCells() const noexcept {
        return ltcCells;
    }
    [[nodiscard]] const graphics::Buffer& getLtcBuffer() const noexcept {
        return ltcBuffer;
    }

    // Whether the light shines through a picture of its world, the shadows of the clouds or the caustics of the water, as it shines through a cookie.
    [[nodiscard]] static bool shinesThroughPicture(const ViewState3D& view, std::uint32_t place);

  private:
    // The picture that a directional light throws on the world where it has no cookie of its own, the caustics of a water or the shadow of a layer of clouds: a square that repeats over the area in meters, at a height of the world, with an offset as a share of the area, and the last row of its cookie, whose numbers `haylen_cookie_caustics` reads.
    struct LightPicture {
        graphics::Texture texture{};
        float area = 1.0F;
        float level = 0.0F;
        math::Vec2 offset{};
        std::array<float, 4> numbers{};
    };

    // The table of the linearly transformed cosines of rectangle lights: cells across the roughness and down the angle of the view, each of eight half floats that split into a vector of each of its two layers, which take the first rows of the data image of the lights on the portable tier.
    static constexpr int kLtcSide = 64;
    static constexpr int kLtcRows = 2 * kLtcSide * kLtcSide / LightClusters3D::kWidth;

    // The records of a row of the data image of the lights on the portable tier, four texels each, and the records that a decal, a reflection probe and a grid of light probes take after those of the lights, before the records of the details of the lights that have any. The lighting of the shader library reads the words of the clusters under those rows.
    static constexpr std::size_t kLightRecordsPerRow = LightClusters3D::kWidth / 4;
    static constexpr std::size_t kLightRowFloats = static_cast<std::size_t>(LightClusters3D::kWidth) * 4;
    static constexpr std::size_t kDecalRecords = 2;
    static constexpr std::size_t kReflectionProbeRecords = 2;
    static constexpr std::size_t kLightProbeGridRecords = 2;
    static constexpr std::size_t kMaxBoxes = RenderWorld3D::kMaxViewDecals + RenderWorld3D::kMaxViewReflectionProbes + RenderWorld3D::kMaxViewLightProbeGrids;
    static constexpr std::size_t kMaxBoxRecords = RenderWorld3D::kMaxViewDecals * kDecalRecords + RenderWorld3D::kMaxViewReflectionProbes * kReflectionProbeRecords + RenderWorld3D::kMaxViewLightProbeGrids * kLightProbeGridRecords;
    static constexpr std::size_t kMaxRecords = 2 * RenderSettings3D::kMaxLights + kMaxBoxRecords;
    static constexpr int kLightRows = static_cast<int>((kMaxRecords + kLightRecordsPerRow - 1) / kLightRecordsPerRow);

    static_assert(kLightRows == 19);

    // The steps of the numbers that a record packs with the type and the channel of a light, and the largest radius of a source that it holds, in meters.
    static constexpr std::size_t kDetailStep = 8;
    static constexpr float kCookieLayers = 512.0F;
    static constexpr float kFogIntensitySteps = 256.0F;
    static constexpr int kSourceStep = 4;
    static constexpr float kMaxPackedSource = 1000.0F;

    // The profiles of the lights of a view lie before its records, in the storage buffer of the records and in the rows of the data image between the table of rectangle lights and the records: each one its samples four to a vector, which the lighting of the shader library reads by the counts of its grid.
    static constexpr std::size_t kProfileVectors = lighting3d::LightProfile3D::kSampleCount / 4;
    static constexpr std::size_t kProfilesVectors = RenderWorld3D::kMaxLightProfiles * kProfileVectors;
    static constexpr int kProfileRows = static_cast<int>(kProfilesVectors / LightClusters3D::kWidth);

    static_assert(kProfileVectors == 256 && kProfileRows == 2);

    // The rows of the words of the clusters of a view whose lights, decals, reflection probes and grids of light probes each reach every cluster, which the storage buffer, or the data image with two words to a texel under the records, never outgrows.
    static constexpr std::size_t kMaxClusterWords = static_cast<std::size_t>(LightClusters3D::kTableWords) + (static_cast<std::size_t>(LightClusters3D::kCellCount) * (RenderSettings3D::kMaxLights + kMaxBoxes) + 1) / 2;
    static constexpr int kMaxClusterRows = static_cast<int>((kMaxClusterWords + LightClusters3D::kWidth - 1) / LightClusters3D::kWidth);

    static_assert(kLtcRows + kProfileRows + kLightRows + (kMaxClusterRows + 1) / 2 <= 2048);

    [[nodiscard]] static std::array<float, 4> getLightExtra(const RenderWorld3D& world, const lighting3d::Light3D& light) noexcept;
    [[nodiscard]] static float packProfileWidth(const math::Vec3& axis) noexcept;
    [[nodiscard]] static float packSource(float radius) noexcept;
    static void writeDecal(const RenderWorld3D::DecalOptions& decal, float share, std::span<LightRecord3D, kDecalRecords> records) noexcept;

    // The boxes that a probe or a grid lights, each larger than the one before it, and how far each one reaches from its position.
    [[nodiscard]] int getBoxLevels(const lighting3d::LightProbeGrid3D& grid) const noexcept;
    [[nodiscard]] int getBoxLevels(const lighting3d::ReflectionProbe3D& probe) const noexcept;
    [[nodiscard]] static float getBoxReach(const lighting3d::LightProbeGrid3D& grid, int level) noexcept;
    [[nodiscard]] static float getBoxReach(const lighting3d::ReflectionProbe3D& probe, int level) noexcept;
    template <typename Held, typename Options> [[nodiscard]] std::size_t chooseBoxes(ViewState3D& view, std::span<const Held> held, Options Held::* options, std::size_t most, std::vector<ViewState3D::BoxCandidate>& chosen) const;
    [[nodiscard]] static LightRecord3D makeBoxRecord(math::Vec3 position, const math::Quat& rotation, math::Vec3 size, float blendDistance) noexcept;
    static void writeReflectionProbe(const lighting3d::ReflectionProbe3D& probe, const ReflectionProbes3D::Light& light, std::span<LightRecord3D, kReflectionProbeRecords> records) noexcept;
    static void writeLightProbeGrid(const lighting3d::LightProbeGrid3D& grid, const LightProbeGrids3D::Light& light, std::span<LightRecord3D, kLightProbeGridRecords> records) noexcept;

    // The details of a light, or nothing for a light whose highlights and layers are those of any light and that has no cookie.
    [[nodiscard]] static std::optional<LightRecord3D> getLightDetails(const lighting3d::Light3D& light, const std::optional<LightPicture>& picture) noexcept;

    // The picture that a light of a view throws, by its place among the lights of the world, or nothing.
    [[nodiscard]] static std::optional<LightPicture> findLightPicture(const ViewState3D& view, std::uint32_t place);
    [[nodiscard]] int writeLightRecords(ViewState3D& view);
    void writeLightProfiles(ViewState3D& view);
    [[nodiscard]] int writeClusterHalves(ViewState3D& view, int rows);

    RendererState3D& shared;
    DecalAtlas3D& decalAtlas;
    ReflectionProbes3D& reflectionProbes;
    LightProbeGrids3D& lightProbeGrids;
    const ViewFog3D& viewFog;

    // The programs that list the lights of the clusters of the views on a device whose `DeviceSupport3D::listsLights` says so.
    std::optional<graphics::Shader> clustersShader;

    // The cells of the table of rectangle lights as floats, which the modern tier reads from a storage buffer of its own and the portable tier from the first rows of the data image of each view.
    std::vector<float> ltcCells;
    graphics::Buffer ltcBuffer;
};

} // namespace haylen::graphics3d
