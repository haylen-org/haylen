#pragma once

#include <cstddef>
#include <cstdint>

#include "3d/graphics/ViewState3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"

namespace haylen::graphics3d {

// The effects of a world that its surfaces carry only in programs of their own: the fog, the volumes of fog and the air of a view, the decals, the probes, the area lights, the cookies and the light profiles. Tells which surfaces of a view they reach, so every other one draws through a smaller program.
class WorldEffects3D final {
    WorldEffects3D() = delete;

  public:
    // Whether any of the effects reaches the view, whose first `taken` lights shine. A view that prepares asks its whole world, since the camera may turn to any of it.
    [[nodiscard]] static bool reachView(const ViewState3D& view, std::size_t taken);

    // Whether the fog, a volume of fog or the air lies in front of the surfaces of the view.
    [[nodiscard]] static bool fogView(const ViewState3D& view);

    // Takes the effects out of a view whose surfaces cannot show them yet. Its lights stay, since the smaller programs draw a light without its cookie and its profile and leave out an area light by themselves.
    static void leaveOut(ViewState3D& view);

    // Keeps the spheres that the decals, the probes and the lights of the view reach, and none for a view that leaves the effects out.
    static void gather(ViewState3D& view, std::size_t taken);

    // Whether one of those spheres reaches the bounds of an instance.
    [[nodiscard]] static bool reachInstance(const ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept;

  private:
    // The spheres that each instance is tested against. With more of them, every lit surface of the view takes the larger program, so the test never costs more than it saves.
    static constexpr std::size_t kMostReaches = 32;

    [[nodiscard]] static bool needsProgram(const lighting3d::Light3D& light) noexcept;
    [[nodiscard]] static bool needsProgram(const ViewState3D& view, std::uint32_t light);
    [[nodiscard]] static bool holdEffects(const RenderWorld3D& world);
};

} // namespace haylen::graphics3d
