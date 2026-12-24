#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/ui/Surface.hpp"
#include "haylen/ui/input/PointerEvent.hpp"

namespace haylen::xr {
class Session;
}

namespace haylen::graphics3d {

class Camera3D;
class GuiPanels3D;

// A panel of the world that shows GUIs, flat or curved, with its size in meters, such as the screen of a machine, a sign or the menu of an app of XR. Its GUIs mount on its `ui::Surface`, which lays them out in the units of the UI, and draw at the resolution that the panel covers in the views of the frame, so their text stays sharp from up close and at an angle, while a panel that no view shows costs nothing. The mouse, the fingers and the pens of the screen reach the GUIs through the camera that shows the panel, under the GUIs of the screen, the rays of `XrControllers3D` through the hands of the player, and any other aim through `RenderWorld3D::point`, all by the rule that the GUIs of the screen follow, so a pointer that no item of the panel takes goes on to the app. Screen readers find the elements of the GUIs where the view on the screen shows them. `Graphics3DPlugin::createGuiPanel` makes one, and it shows once `RenderWorld3D::addPart` adds it to a world.
class GuiPanel3D final : public RenderWorld3D::Part {
  public:
    // The size in meters, whose width runs along the arc of a curved panel, the units of the UI in a meter, and the radius of the curve in meters, 0 for a flat panel, above 0 for one that bends around the viewer and below 0 for one that bends away. The resolution is the pixels in a unit of the UI, or 0 for the pixels that the views of each frame show, and the longest side of the image stays within `maxSide` pixels. The color that the image clears to and the color that multiplies the panel are sRGB. A panel that is not interactive lets every pointer and every ray of the world through, a press that its GUIs take moves the keys to its surface unless `focusOnPress` is off, and screen readers leave a decorative one out. The rest draws the panel as a `Billboard3D` does, besides its colors, which show as the theme gives them, without the fog of the view, unless `toneMapped` asks for its tone mapping. The fog then lies in front of the panel too, besides one whose `fog` is off.
    struct Options {
        math::Vec2 size{1.6F, 0.9F};
        float unitsPerMeter = 400.0F;
        float curveRadius = 0.0F;
        float resolution = 0.0F;
        int maxSide = 2048;
        math::Color clearColor = math::Color::transparent();
        math::Color color = math::Color::white();
        bool interactive = true;
        bool focusOnPress = true;
        bool decorative = false;
        bool depthTest = true;
        bool lit = false;
        bool toneMapped = false;
        bool fog = true;
        int renderOrder = 0;
        std::uint32_t layers = 0xFFFFFFFFU;
        bool castsShadows = false;
        bool receivesShadows = true;
        bool visible = true;
        math::Mat4 transform = math::Mat4::identity();

        // Throws `std::invalid_argument` for a size without area, a curve that closes on itself, units and a resolution that make no image, a longest side that no surface takes, a render order that no material takes, a color that is not finite and a transform that no instance takes.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // The surface of the panel ends with the owner. Throws as `Options::check` does, and `std::logic_error` once the plugin stopped.
    GuiPanel3D(std::shared_ptr<GuiPanels3D> sharedPanels, const Options& value, core::Lifetime owner);
    ~GuiPanel3D() override;

    // The surface that the GUIs of the panel mount on.
    [[nodiscard]] const std::shared_ptr<ui::Surface>& getSurface() const noexcept;

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);
    void setTransform(const math::Mat4& value);

    // The point of the world where a point of the surface lies, in the units of the UI from its top left corner.
    [[nodiscard]] math::Vec3 getWorldPoint(math::Vec2 point) const noexcept;

    // The point of the surface where a ray of the world meets the front of the panel, or nothing.
    [[nodiscard]] std::optional<math::Vec2> findPoint(const math::Ray3D& ray) const;

    // Where the topmost view of the last frame shows a point of the surface on the screen, in design units, or nothing while no view on the screen shows the panel.
    [[nodiscard]] std::optional<math::Vec2> getScreenPoint(math::Vec2 point) const;

    // Shows the panel as a composition layer of a session of XR, which the runtime samples straight for the lenses, so its text is as sharp as the headset can show, over the world and without its depth. The app calls it in each frame that it updates, with the camera that places the space of the session, as `XrControllers3D::update` takes it, and the pointers go on reaching the panel in the world. Returns whether the panel shows as a layer. It stays in the world, as before the call, where the runtime composes no layers, and while the session does not run or the transform squashes the panel flat. A panel that bends away from the viewer throws `std::invalid_argument`, since no layer has its shape.
    bool updateLayer(xr::Session& session, const Camera3D& camera);

    // Takes the panel back into the world.
    void removeLayer() noexcept;
    [[nodiscard]] bool isLayer() const noexcept;

    void see(const RenderWorld3D::View& view) override;
    [[nodiscard]] bool owns(MeshInstance3D instance) const noexcept override;
    [[nodiscard]] bool takesPointers(MeshInstance3D instance) const noexcept override;
    bool handlePointer(const ui::PointerEvent& event, const math::Ray3D& ray, const RenderWorld3D::Hit* hit) override;
    void prepare(RenderWorld3D& world) override;
    void shiftOrigin(const math::DVec3& offset) override;
    void leave(RenderWorld3D& world) noexcept override;

  private:
    friend class GuiPanels3D;
    struct State;

    // Forgets where the panel showed on the screen once a frame drew its views and none of them on the screen showed it.
    void endViews() noexcept;

    // Gives the surface the pixels that the views of the last frame showed and hides it while none did, and returns whether either changed.
    bool settle();

    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d
