#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/InstanceCulling3D.hpp"
#include "3d/graphics/RecordStream3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "3d/graphics/WorldRecords3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Sphere3D.hpp"

namespace haylen::graphics3d {

// Asks the compute programs to cull the copies of the draws of many copies, by the planes of the view and by the surfaces that hide them.
class CopyCulling3D final {
  public:
    // The compute programs that cull copies, in the order of `kCullingPrograms`.
    enum class CullingProgram : std::uint8_t {
        Frustum,
        Occlusion,
        FirstLevel,
        Level,
    };

    CopyCulling3D(RendererState3D& state, const WorldRecords3D& records) noexcept : shared(state), worldRecords(records) {}

    void loadCulling();
    void drawOccluders(ViewState3D& view) const;
    [[nodiscard]] bool isOccluded(const ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place, const math::Sphere3D& drawn) const noexcept;
    [[nodiscard]] bool hidesCopies(const ViewState3D& view) const noexcept;
    void askCulling(ViewState3D& view, const RenderWorld3D::Instances& instances) const;
    void prepareCulling();
    void listCulling(ViewState3D& view) const;
    void writeCulling(ViewState3D& view);
    [[nodiscard]] bool isCullingReady(InstanceCulling3D::Test test) const;
    [[nodiscard]] gpu::Device::Pipeline getCullingPipeline(CullingProgram program) const;

    [[nodiscard]] const std::vector<graphics::ComputeProgram>& getCullingPrograms() const noexcept {
        return cullingPrograms;
    }

  private:
    static constexpr std::array<std::string_view, 4> kCullingPrograms{"culling3d_frustum", "culling3d_occlusion", "culling3d_first_level", "culling3d_level"};
    static constexpr std::size_t kMaxOccluders = 64;
    static constexpr float kOccluderShare = 0.1F;

    static constexpr std::uint32_t kMaxOccluderIndices = 300'000;

    void collectOccluders(ViewState3D& view, const RenderWorld3D::Instances& instances) const;
    static void cullDraw(DrawItem3D& draw, RecordStream3D& stream, const RenderWorld3D::Instances& instances, std::span<const math::Plane3D> planes, InstanceCulling3D::Test test, bool casts);

    RendererState3D& shared;
    const WorldRecords3D& worldRecords;

    // The compute programs that cull the copies of the draws of many copies, on a device whose `DeviceSupport3D::cullsCopies` says so, in the order of `CopyCulling3D::CullingProgram`, and the surfaces that hide copies: the most that a view draws, the smallest share of the narrower side of the view that one covers and the most indices it draws, past which its draw costs more than it saves.
    std::vector<graphics::ComputeProgram> cullingPrograms;
};

} // namespace haylen::graphics3d
