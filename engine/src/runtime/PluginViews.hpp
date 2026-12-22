#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/platform/NativeOverlayClient.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewContentClient.hpp"
#include "haylen/platform/NativeViewProvider.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#include "haylen/platform/NativeViewsProvider.hpp"
#include "runtime/NativeViewMakersService.hpp"

namespace haylen::platform {

// Provides `haylen.platform.NativeViews` on the desktops with the views that the engine parts of plugins make through `haylen.platform.NativeViewMakers`. A view of the `stream` mode is a picture whose frames the plugin pushes into a video stream, and a view of the `layered` mode is a child window of the window of the app, where the window system takes one, which the platform places, clips and fades with its node through its `Children` once a frame of the engine ended. The child windows lie over the canvas of the window, so the stacking is `overlays` where the platform opens an overlay over them, and `above` elsewhere.
class PluginViews final : public NativeViewsProvider {
  public:
    // How a platform places the child windows of views, all on the frame thread: why the window of the app takes no children now, such as a window system that places no window of a plugin inside it, or nothing where it takes them, the window that the children lie in, the child of a view that the plugin made with the root of its accessible tree, which the screen reader of a platform that reads a view inside the element of its node adopts, the place of a child for the frame, a child that goes away with its view, the focus that goes back to the window of the app, the places of a frame that apply together, whether the graphics API of the app draws into overlays over the children, and an overlay.
    struct Children {
        std::function<std::string_view()> getMissing;
        std::function<std::uint64_t()> getParent;
        std::function<void(std::uint64_t view, std::uint64_t window, std::string_view accessible)> adopt;
        std::function<void(std::uint64_t window, const NativeViewClient::Frame& frame, NativeViewsClient::Interaction interaction)> place;
        std::function<void(std::uint64_t view, std::uint64_t window)> forget;
        std::function<void()> blur;
        std::function<void()> commit;
        std::function<bool()> canOverlay;
        std::function<NativeOverlayClient()> openOverlay;
    };

    PluginViews(std::shared_ptr<NativeViewMakersService> registry, Children value);

    [[nodiscard]] NativeViewsClient::Stacking getStacking() noexcept override;
    [[nodiscard]] NativeOverlayClient openOverlay() override;
    [[nodiscard]] NativeViewClient create(HaylenCallback events, const NativeViewsClient::Options& options) override;

    // Applies the places of the child windows once a frame of the engine ended.
    static void hearPlayer(const core::EmbeddingClient::Report& report);

  private:
    // One view, which holds the content of its plugin until its node releases it.
    class PluginView final : public NativeViewProvider {
      public:
        PluginView(PluginViews& owner, const NativeViewsClient::Options& options, core::ContractCallback events);
        ~PluginView() override;

        PluginView(const PluginView&) = delete;
        PluginView& operator=(const PluginView&) = delete;

        // Makes the content with the maker and reports the view ready once its child window is known.
        void start(NativeViewMakerClient maker, const NativeViewsClient::Options& options);

        void update(const NativeViewClient::Frame& frame) override;
        void setParams(std::string_view params) noexcept override;
        void pointer(const NativeViewClient::Pointer& pointer) override;
        void key(const NativeViewClient::Key& key) override;
        void text(std::string_view text) noexcept override;
        void focus(NativeViewClient::FocusEntry entry) noexcept override;
        void blur() noexcept override;
        void release() noexcept override;

      private:
        void report(const NativeViewsClient::Event& event) const;

        PluginViews& views;
        std::uint64_t id;
        NativeViewsClient::Mode mode;
        NativeViewsClient::Interaction interaction;
        core::ContractCallback listener;
        std::optional<NativeViewContentClient> content;
        std::uint64_t window = 0;
        bool shown = false;
    };

    std::shared_ptr<NativeViewMakersService> makers;
    Children children;
    bool listening = false;
};

} // namespace haylen::platform
