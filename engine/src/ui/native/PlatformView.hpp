#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#include "haylen/ui/native/NativeView.hpp"

namespace haylen::ui {

// The view of the platform behind a `nativeView` node, which lives as long as the node that shows it, or the node that takes its place when its GUI builds it again, and lets the platform go when it ends. What the platform reports waits here until the node draws, on the frame thread.
class PlatformView final {
  public:
    using Request = NativeView::Request;

    // A report of the view that its node hands its listeners.
    struct Notice {
        platform::NativeViewsClient::EventKind kind = platform::NativeViewsClient::EventKind::Ready;
        std::string name{};
        std::string data{};
        core::Failure failure{};
    };

    // Asks the platform for the view in the window of the app, or in the window of the output of that number, which throws the failure of the service, such as a mode that the platform does not show.
    [[nodiscard]] static std::shared_ptr<PlatformView> create(const platform::NativeViewsClient& views, std::uint64_t id, Request request, std::string_view params, std::uint32_t output);

    PlatformView(std::uint64_t number, Request asked, std::string_view held) : id(number), request(std::move(asked)), params(held) {}
    ~PlatformView();

    PlatformView(const PlatformView&) = delete;
    PlatformView& operator=(const PlatformView&) = delete;

    // Places the view for the frame that the engine draws now, and hides it once while its node does not draw. A view that failed takes no frame.
    void update(const platform::NativeViewClient::Frame& frame);
    void hide();

    // Whether the frame shows the view where the last frame that showed it did not, or shows a view that is hidden.
    [[nodiscard]] bool moves(const platform::NativeViewClient::Frame& frame) const noexcept;

    // Hands the view the parameters of its node once they differ from those it holds, since a GUI that builds its node again sets the same ones. A view that takes none fails with the reason.
    void setParams(std::string_view value);

    // Follows the focus of the GUI on the node of the view, at the entry that moved it onto the node or nothing while the node does not hold it: the focus that comes gives the view the keyboard, unless the view took it by itself, such as by a click, and the focus that leaves takes the keyboard back from the view. A platform takes the keyboard from its views as the person presses outside them, such as Android under a finger, so a view without it takes it again once the ring of the GUI shows on its node again.
    void followFocus(std::optional<platform::NativeViewClient::FocusEntry> entry, bool ringVisible) noexcept;

    // Hands a view that the platform shows as a picture the input that its node took. A pointer lands in framebuffer pixels from the top left of the view by the last frame that the view took, and a call that the platform refuses fails the view.
    void sendPointer(platform::NativeViewClient::Pointer pointer, math::Vec2 windowPosition);
    void sendKey(const platform::NativeViewClient::Key& key);
    void sendText(std::string_view text) const noexcept {
        client.text(text);
    }

    [[nodiscard]] std::uint64_t getId() const noexcept {
        return id;
    }
    [[nodiscard]] const Request& getRequest() const noexcept {
        return request;
    }
    [[nodiscard]] bool isReady() const noexcept {
        return ready;
    }
    [[nodiscard]] bool isShown() const noexcept {
        return shown;
    }
    [[nodiscard]] bool hasFailed() const noexcept {
        return failed;
    }

    // The last frame that showed the view, whose touch regions are the parts that the GUI covered and kept for its pointer, which the inspector lists.
    [[nodiscard]] const platform::NativeViewClient::Frame& getPlacedFrame() const noexcept {
        return placed;
    }

    // The band of the window that the GUI drew over the view in the overlay of its layer in the last frame, in framebuffer pixels, which is empty while nothing draws over the view.
    [[nodiscard]] const math::Rect2D& getOverlayBand() const noexcept {
        return overlayBand;
    }
    void setOverlayBand(const math::Rect2D& value) noexcept {
        overlayBand = value;
    }

    // The video stream of its plugin that holds the frames of a view of the `texture` or the `stream` mode, which the platform names once the view is ready.
    [[nodiscard]] const std::string& getStream() const noexcept {
        return stream;
    }

    // The texture of the frames of that stream, which the node of a view of the `texture` or the `stream` mode draws once the view is ready.
    [[nodiscard]] const graphics::Texture& getPicture() const noexcept {
        return picture;
    }
    void setPicture(graphics::Texture value) noexcept {
        picture = std::move(value);
    }

    // The size that the content of the view prefers, in framebuffer pixels, once the view measured it.
    [[nodiscard]] const std::optional<math::Vec2>& getPreferredSize() const noexcept {
        return preferredSize;
    }

    // Whether the preferred size changed since the node last asked, which lays the node out again.
    [[nodiscard]] bool takeSizeChange() noexcept {
        return std::exchange(sizeChanged, false);
    }

    // Hands the visitor the reports that arrived since the last call, in the order they arrived, in storage that the next call reuses.
    template <typename Visitor> void readNotices(Visitor&& visitor) {
        reading.clear();
        std::swap(reading, notices);
        for (const Notice& notice : reading) {
            visitor(notice);
        }
    }

  private:
    // Runs a call into the view of the platform, which a view that failed takes no more, and fails the view with the sentence of a call that the platform refuses.
    template <typename Call> void guard(Call&& call) {
        if (failed) {
            return;
        }

        try {
            call();
        } catch (const core::ContractError& error) {
            fail(core::Failure::from(error));
        }
    }

    void send(const platform::NativeViewClient::Frame& frame);
    void fail(const core::Failure& failure);
    void apply(const platform::NativeViewsClient::Event& event);

    std::uint64_t id;
    Request request;
    std::string params;
    platform::NativeViewClient client;
    platform::NativeViewClient::Frame placed;
    std::vector<HaylenRect> placedTouchRegions;
    math::Rect2D overlayBand;
    std::string stream;
    graphics::Texture picture;
    std::vector<Notice> notices;
    std::vector<Notice> reading;
    std::optional<math::Vec2> preferredSize;
    bool ready = false;
    bool failed = false;
    bool sizeChanged = false;
    bool shown = false;

    // Whether the view holds the focus of the keyboard of the platform, and whether the focus of the GUI and its ring were on its node in the last frame it drew.
    bool keyboard = false;
    bool guiFocused = false;
    bool ringShown = false;
};

} // namespace haylen::ui
