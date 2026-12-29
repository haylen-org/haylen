#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/input/KeyModifiers.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

class PlatformView;
class PropertyReader;

// A node that shows a view of a plugin, such as a map or a web page, which the platform places where the node lies and moves with it, under the content of the GUI that draws after it. A view of the `texture` or the `stream` mode is a picture that the node draws with every style and effect of the node, and the node hands the view the pointers, keys and text that it takes. A view that takes the focus is a control of the focus of its GUI: the focus that Tab or any other move brings to the node goes into the view, and the Tab that leaves the controls of the view goes on to the control after the node or before it. Its one child is the placeholder, which shows while the view is not ready, where the view failed and on a platform without native views. The calls of the app reach the view through the bridge as methods of its plugin with the number of the view in `view`.
class NativeView final : public Component {
  public:
    // Where the size of the node comes from: its own sizes, or the size that the content of the view prefers once the view measured it.
    enum class Fit : std::uint8_t {
        Fixed,
        Content,
    };

    // What a node asks the platform to show, which a node whose properties name another view asks for anew.
    struct Request {
        std::string plugin;
        std::string view;
        platform::NativeViewsClient::Mode mode = platform::NativeViewsClient::Mode::Layered;
        platform::NativeViewsClient::Interaction interaction = platform::NativeViewsClient::Interaction::Cooperative;
        bool focusable = false;

        [[nodiscard]] bool operator==(const Request&) const = default;
    };

    // The view became ready and shows its content.
    struct Ready {
        static constexpr std::string_view kName = "ready";

        static void describe(core::TypeBuilder<Ready>& type) {
            type.name("NativeViewReady").category(core::TypeDescriptor::Category::Event);
        }
    };

    // The view failed, or the platform shows no views of the node, with the sentence that says why and the code that apps compare: `notFound` for a plugin that added no view of the name, `unsupported` where the platform cannot show it, the one that the plugin gave, or `failed`.
    struct Failed {
        static constexpr std::string_view kName = "fail";

        std::string code;
        std::string message;

        static void describe(core::TypeBuilder<Failed>& type) {
            type.name("NativeViewFailed").category(core::TypeDescriptor::Category::Event).field<&Failed::code>("code").field<&Failed::message>("message");
        }
    };

    // The plugin sent an event of the view, with the kind that the plugin names it by, such as `moved`, and the value that the plugin gave, such as a map of its fields, which no property of a type holds, since the event of every node already carries the name `nativeEvent`.
    struct Event {
        static constexpr std::string_view kName = "nativeEvent";

        std::string kind;
        core::Variant data;

        static void describe(core::TypeBuilder<Event>& type) {
            type.name("NativeViewEvent").category(core::TypeDescriptor::Category::Event).field<&Event::kind>("kind");
        }
    };

    NativeView() : Component(makeDefaults()) {}

    static void describe(KindBuilder<NativeView>& builder);

    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return 1;
    }

    // The plugin that brings the view, which the calls of the app reach.
    [[nodiscard]] const std::string& getPlugin() const noexcept {
        return plugin;
    }

    // The number of the view that the node shows, which the bridge calls of its plugin name it by, or nothing while the node shows none.
    [[nodiscard]] std::optional<std::uint64_t> getViewId() const noexcept;

    [[nodiscard]] PointerCoverage getPointerCoverage() const noexcept override;
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;
    [[nodiscard]] bool takesHoverAndWheel() const noexcept override;

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return getCommon().focusable;
    }

    // A picture of a view takes every key but tab and escape, which move the focus out of the node and go back, and the directions, while its node holds the focus.
    void handlePointer(InputContext& input, const PointerEvent& event) override;
    bool handleKey(InputContext& input, const KeyEvent& event) override;
    bool handleText(InputContext& input, const TextEvent& event) override;
    [[nodiscard]] bool usesFocusDirection(FocusDirection) const noexcept override {
        return showsPicture();
    }

    // The view of the node with its number, its mode, who takes the pointer over it, whether it covers the content over it, and whether it shows, draws as a picture, waits or failed. A view that shows adds where the last frame placed it in framebuffer pixels, its clip, its layer and its opacity, the touch regions where the GUI over it keeps the pointer, and the band of the overlay that the GUI drew over it.
    void describeInspection(core::Json& details) const override;

    // A view that the platform shows itself is an element whose own elements a screen reader reaches in the place of the node.
    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void drawingStopped(Context& context) override;
    void mountEnded(Context& context) override;
    void saveKeptState(NodeStateStore::State& state) const override;
    void restoreKeptState(const NodeStateStore::State& state) override;

  private:
    void readParams(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeParams(std::string_view name) const;

    // Makes the view that the properties of the node name, lets go of a view that names another one and reports a view that the platform cannot make.
    void showView(Context& context);
    void fail(Context& context, core::Failure failure);
    void deliverNotices(Context& context);

    // Emits an event of the plugin with the value of its JSON.
    void tell(Context& context, const std::string& kind, const std::string& data);
    [[nodiscard]] std::optional<core::Failure> showPicture(Context& context);
    void place(Context& context);
    void followFocus(Context& context);

    // Whether the properties of the node ask for the view of the request, which compares them without making a request.
    [[nodiscard]] bool asksFor(const Request& request) const noexcept;
    [[nodiscard]] bool isShowingView() const noexcept;

    // The contract names the devices of pointers and the buttons of the mouse as the UI does, so a value goes over by its name.
    template <typename To, typename From> [[nodiscard]] static To convert(From value) {
        return core::EnumNames<To>::fromName(core::EnumNames<From>::name(value)).value();
    }

    // The common properties of a native view, which keeps out of the order of the focus unless the app makes it `focusable`.
    [[nodiscard]] static CommonProperties makeDefaults();

    [[nodiscard]] static platform::NativeViewClient::Modifiers convert(input::KeyModifiers modifiers) noexcept;

    [[nodiscard]] std::array<float, 4> getCornerRadii(const math::Rect2D& bounds, bool rightToLeft) const noexcept;

    // Whether the node draws the view as a picture, which a view of the `texture` or the `stream` mode is once it is ready.
    [[nodiscard]] bool showsPicture() const noexcept;

    [[nodiscard]] static core::Json writeRect(const math::Rect2D& rect);

    std::string plugin;
    std::string view;
    core::Json params = core::Json::object();
    platform::NativeViewsClient::Mode mode = platform::NativeViewsClient::Mode::Layered;
    platform::NativeViewsClient::Interaction viewInteraction = platform::NativeViewsClient::Interaction::Cooperative;
    bool exclusive = false;
    Fit fit = Fit::Fixed;

    std::shared_ptr<PlatformView> platformView;
    std::string typed;
    std::optional<Request> failedRequest;
    bool paramsChanged = false;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::NativeView::Fit> : EnumTable<haylen::ui::NativeView::Fit> {
    static constexpr std::array<Entry, 2> kNames{{
        {"fixed", Value::Fixed},
        {"content", Value::Content},
    }};
};

} // namespace haylen::core
