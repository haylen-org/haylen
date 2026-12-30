#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/TransitionEffect.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/NativeOverlayClient.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "ui/native/PlatformView.hpp"

namespace haylen::core {

class Engine;
struct SceneView;

} // namespace haylen::core

namespace haylen::graphics2d {

class Renderer2D;

} // namespace haylen::graphics2d

namespace haylen::ui {

class Component;
class DisplayList;
class NodeTable;

// Places the native views of the GUIs once every GUI drew a frame: the frame of each view in framebuffer pixels with its transform, clip, opacity and visibility, and the parts of it that the content of the GUIs drawn after it covers, where the pointer reaches the GUI. A view marked `exclusive` keeps every pointer, and in development the log names the node that would cover it. Everything it keeps from frame to frame lives in storage that the next frame reuses, so a frame that places what the frame before placed allocates nothing.
class NativeViewCompositor final {
  public:
    // Where a point of the UI lands in framebuffer pixels of the window: the place of the point zero and the pixels of one unit along each axis.
    struct Mapping {
        math::Vec2 origin{};
        math::Vec2 scale{1.0F, 1.0F};
    };

    // Where a node drew its view in the frame: the rectangle of the node before its transform, the transforms around it, the clip of its pane in the units of the node, the entry of the node in the display list that it drew into, whether the node draws the view as a picture, the radii of its corners from the top left clockwise and the axes along which an area around the node moves its content with a drag.
    struct Placement {
        math::Rect2D bounds;
        Context::Reshape reshape;
        std::optional<math::Rect2D> clip;
        std::size_t entry = 0;
        bool exclusive = false;
        bool picture = false;
        std::array<float, 4> radii{};
        bool dragsHorizontally = false;
        bool dragsVertically = false;
        Backend::Cut cut;
    };

    // Where the views of the compositor show: the window of the app, the window of an output, which its render target fills, or a render target that the app shows itself, which shows a view only as a picture.
    struct Destination {
        enum class Kind : std::uint8_t {
            Window,
            Output,
            Target,
        };

        Kind kind = Kind::Window;
        std::uint32_t output = 0;
    };

    // Makes the compositor of one destination, which numbers its views from the counter that every compositor of the UI shares, so the bridge names each view of the app by a number of its own.
    NativeViewCompositor(core::Engine& owner, platform::NativeViewsClient service, Destination shown, std::uint64_t& numbers);
    ~NativeViewCompositor();

    NativeViewCompositor(const NativeViewCompositor&) = delete;
    NativeViewCompositor& operator=(const NativeViewCompositor&) = delete;

    // Whether the platform shows native views, which a node without them answers with its placeholder.
    [[nodiscard]] bool isPresent() const noexcept {
        return views.isPresent();
    }

    // How the platform stacks its views with the content of the GUIs.
    [[nodiscard]] platform::NativeViewsClient::Stacking getStacking() const noexcept {
        return stacking;
    }

    // Asks the platform for a view with the next number of the UI, which throws the failure of the platform, or a view of the `layered` mode that the destination cannot show.
    [[nodiscard]] std::shared_ptr<PlatformView> create(PlatformView::Request request, std::string_view params);

    // The texture of the frames of a video stream of a plugin, which the engine uploads at the start of every frame from then on, or nothing when the plugin has not opened the stream.
    [[nodiscard]] std::optional<graphics::Texture> findPicture(std::string_view plugin, std::string_view stream);

    // The views placed from here on belong to the GUIs of a view of the scenes, so they show as its image does while a transition draws it, moved, clipped and faded with it, or hidden where they cannot follow the effect. Without a view they show as their nodes do, as the GUIs do that draw straight onto the screen.
    void follow(const core::SceneView* view) noexcept;

    // Starts the frame, which forgets the lists and the views of the last one.
    void beginFrame() noexcept;

    // A GUI starts drawing into its display list, whose nodes lie over the views of the GUIs that drew before it.
    void noteList(const DisplayList& list, const NodeTable* table);

    // A layer over the GUIs painted an area in UI units in this frame, which covers every view under it.
    void noteLayer(const math::Rect2D& painted);

    // A node drew its view into the display list of the GUI that draws it.
    void place(const std::shared_ptr<PlatformView>& view, const Component& node, const DisplayList& list, const Placement& placement);

    // Sends every view placed in the frame where it lies, once every GUI drew, and draws the content of the GUIs over each view into the overlay right over it where the platform stacks its views with overlays. Where the platform stacks its views under the canvas of the window, a frame that shows a view writes the alpha of the window, which the nodes of the views erase.
    void publish(const Mapping& value, graphics2d::Renderer2D& renderer, Backend& backend);

    // A view that showed leaves the window in this frame, which presents with that change of the window.
    void noteHidden();

    // A length in framebuffer pixels in units of the UI, by the mapping of the last frame.
    [[nodiscard]] math::Vec2 toUnits(math::Vec2 pixels) const noexcept;

  private:
    struct Noted {
        const DisplayList* list = nullptr;
        const NodeTable* table = nullptr;
    };

    struct Placed {
        std::weak_ptr<PlatformView> view;
        const Component* node = nullptr;
        Placement placement;
        std::size_t list = 0;
        std::optional<core::TransitionEffect::Placement> scene{};
    };

    // An overlay that the platform opened, with the surface of the GPU device that shows it and the render target that the content over its view draws into, which the frames reuse while their sizes stay.
    struct Overlay {
        platform::NativeOverlayClient client;
        int surface = 0;
        gpu::Surface::Size surfaceSize{};
        graphics::RenderTarget target{};
        std::uint32_t layer = 0;
        bool shown = false;
    };

    [[nodiscard]] math::Rect2D toPixels(const math::Rect2D& rect) const noexcept;
    [[nodiscard]] platform::NativeViewClient::Frame makeFrame(const Placement& placement) const;

    // Moves, clips and fades a frame as the image of its scene shows on the screen, or hides it for a scene that it cannot follow.
    void followScene(platform::NativeViewClient::Frame& frame, const std::optional<core::TransitionEffect::Placement>& scene) const;
    [[nodiscard]] math::Rect2D moveWithScene(const math::Rect2D& pixels, const core::TransitionEffect::Placement& scene) const;

    // Where the UI lands while the image of a scene shows in an area of the screen.
    [[nodiscard]] Mapping mapScene(const core::TransitionEffect::Placement& scene) const;

    // Gathers the parts of the view that the content over it keeps from the pointer into the touch regions of the frame, and returns whether anything draws over it.
    [[nodiscard]] bool collectCovers(const Placed& entry, const Backend& backend);
    [[nodiscard]] static bool isOver(const Placed& entry, std::size_t list, std::size_t index, std::optional<Panes::Id> pane, const Backend& backend) noexcept;
    [[nodiscard]] bool addCover(const Placed& entry, const Noted& noted, std::size_t index, const math::Rect2D& shown);
    [[nodiscard]] bool addPaneCovers(const Placed& entry, const math::Rect2D& shown, const Backend& backend);

    // Whether the view keeps every pointer, because it is exclusive or the platform stacks its views over everything.
    [[nodiscard]] bool keepsPointers(const Placed& entry) const noexcept;

    // Adds a part of the view that the GUI keeps, in pixels, unless a part of the view that holds it is there already.
    void addTouchRegion(const math::Rect2D& pixels);

    // Draws the content of the GUIs over the view of a layer into an overlay, the overlays of the frame taken in order and opened by the platform the first time, and hides the overlays that no view used in the frame.
    void drawOverlay(std::size_t index, std::uint32_t layer, const math::Rect2D& pixels, const Backend::Cut& cut, const core::TransitionEffect::Placement& scene, graphics2d::Renderer2D& renderer, Backend& backend);
    void hideOverlays(std::size_t used);

    // Lets go of the surfaces of the overlays with a GPU device that was lost, which the next frame opens again on the one that replaced it.
    void releaseSurfaces();
    [[nodiscard]] static bool isInside(const DisplayList& list, std::size_t entry, std::size_t outer) noexcept;
    void logCover(const Placed& entry, const Noted& noted, std::size_t index);

    // Names a node in a sentence of the log by its id, or by its kind for a node without one.
    [[nodiscard]] static std::string describe(const Component* node);

    core::Engine& engine;
    platform::NativeViewsClient views;
    Destination destination;
    std::uint64_t& nextId;
    platform::NativeViewsClient::Stacking stacking = platform::NativeViewsClient::Stacking::Overlays;
    bool logsCovers;
    bool overlaysFailed = false;
    std::vector<Overlay> overlays;
    Mapping mapping;

    // The view of the scenes that the GUIs draw into, with how it shows in this frame once a native view asked, since an effect of a script answers through Lua.
    const core::SceneView* sceneView = nullptr;
    std::optional<std::optional<core::TransitionEffect::Placement>> scenePlacement;
    std::vector<Noted> lists;
    std::vector<math::Rect2D> layerCovers;
    std::vector<Placed> placed;
    std::vector<HaylenRect> touchRegions;
    std::vector<std::uint64_t> loggedCovers;
    core::LifetimeSource lifetime;
};

} // namespace haylen::ui
