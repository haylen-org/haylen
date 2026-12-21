#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

class PlatformView;
class PropertyReader;

// A node that shows a view of a plugin, such as a map or a web page, which the platform places where the node lies and moves with it, under the content of the GUI that draws after it. Its one child is the placeholder, which shows while the view is not ready, where the view failed and on a platform without native views. The calls of the app reach the view through the bridge as methods of its plugin with the number of the view in `view`.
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

    // The view failed, or the platform shows no views of the node, with the sentence that says why.
    struct Failed {
        static constexpr std::string_view kName = "failed";

        std::string message;

        static void describe(core::TypeBuilder<Failed>& type) {
            type.name("NativeViewFailed").category(core::TypeDescriptor::Category::Event).field<&Failed::message>("message");
        }
    };

    // The plugin sent an event of the view, with the kind that the plugin names it by, such as `moved`, and its JSON as text, since the event of every node already carries the name `nativeEvent`.
    struct PluginEvent {
        static constexpr std::string_view kName = "nativeEvent";

        std::string kind;
        std::string data;

        static void describe(core::TypeBuilder<PluginEvent>& type) {
            type.name("NativeViewEvent").category(core::TypeDescriptor::Category::Event).field<&PluginEvent::kind>("kind").field<&PluginEvent::data>("data");
        }
    };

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

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return focusable;
    }

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void drawingStopped(Context& context) override;
    void saveKeptState(NodeStateStore::State& state) const override;
    void restoreKeptState(const NodeStateStore::State& state) override;

  private:
    void readParams(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeParams(std::string_view name) const;

    // Makes the view that the properties of the node name, lets go of a view that names another one and reports a view that the platform cannot make.
    void showView(Context& context);
    void fail(Context& context, std::string message);
    void deliverNotices(Context& context);
    void place(Context& context);

    // Whether the properties of the node ask for the view of the request, which compares them without making a request.
    [[nodiscard]] bool asksFor(const Request& request) const noexcept;
    [[nodiscard]] bool isShowingView() const noexcept;

    std::string plugin;
    std::string view;
    core::Json params = core::Json::object();
    platform::NativeViewsClient::Mode mode = platform::NativeViewsClient::Mode::Layered;
    platform::NativeViewsClient::Interaction interaction = platform::NativeViewsClient::Interaction::Cooperative;
    bool exclusive = false;
    Fit fit = Fit::Fixed;
    bool focusable = false;

    std::shared_ptr<PlatformView> platformView;
    std::optional<Request> failedRequest;
    bool paramsChanged = false;
    bool focused = false;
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
