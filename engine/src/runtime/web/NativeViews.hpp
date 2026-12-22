#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/NativeOverlayClient.hpp"
#include "haylen/platform/NativeOverlayProvider.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewProvider.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#include "haylen/platform/NativeViewsProvider.hpp"

namespace haylen::platform::web {

// The native views of the page, which the web platform provides as `haylen.platform.NativeViews`. Each view is an element that the factory of a web module of a plugin makes, which the `HaylenNativeViews` of `platform/web/haylen-page.js` lays in a layer over the box of the canvas at the place of its node. With WebGPU the views stack with overlays, page canvases that the device draws the content of the GUIs over each view into, and with WebGL2, whose context draws into one canvas, the views lie under the canvas and the GUIs erase their shapes from it. The page applies the frames of every view and overlay once the frame of the engine ended, in the task that drew it, and in the Worker mode the overlays draw into canvases of the worker whose images travel to the page with the frames.
class NativeViews final : public NativeViewsProvider {
  public:
    [[nodiscard]] NativeViewsClient::Stacking getStacking() noexcept override;
    [[nodiscard]] NativeOverlayClient openOverlay(std::uint32_t output) override;
    [[nodiscard]] NativeViewClient create(HaylenCallback events, const NativeViewsClient::Options& options) override;

    // Hands an event of the page to the view with the id, which ignores it once the view was released.
    void report(std::uint64_t view, const NativeViewsClient::Event& event) const;

    // Applies the frames of the views and the overlays on the page once a frame of the engine ended.
    static void hearPlayer(const core::EmbeddingClient::Report& report);

  private:
    // One view of the page, which ends once its node releases it.
    class PageView final : public NativeViewProvider {
      public:
        PageView(NativeViews& owner, std::uint64_t value, HaylenCallback events);
        ~PageView() override;

        PageView(const PageView&) = delete;
        PageView& operator=(const PageView&) = delete;

        void update(const NativeViewClient::Frame& frame) override;
        void setParams(std::string_view params) noexcept override;
        void pointer(const NativeViewClient::Pointer& pointer) override;
        void key(const NativeViewClient::Key& key) override;
        void text(std::string_view text) noexcept override;
        void focus(NativeViewClient::FocusEntry entry) noexcept override;
        void blur() noexcept override;
        void release() noexcept override;

        void report(const NativeViewsClient::Event& event) const;

      private:
        // The values of a frame in the order the page reads them: the rectangle, the linear part and the translation of the transform, the clip, the radii, the opacity, whether it shows, the layer and the axes that the GUI drags.
        static constexpr std::size_t kFrameValues = 23;

        [[nodiscard]] static int toBits(const NativeViewClient::Modifiers& held) noexcept;

        NativeViews& views;
        std::uint64_t id;
        core::ContractCallback listener;
        std::array<float, kFrameValues> values{};

        // The touch regions of the frame as four numbers each, in storage that the next frame reuses.
        std::vector<float> regions;
    };

    // One overlay of the page, a canvas over the view of its layer, which the WebGPU device finds under a name of its own.
    class PageOverlay final : public NativeOverlayProvider {
      public:
        PageOverlay(int value, std::uint32_t output);
        ~PageOverlay() override;

        PageOverlay(const PageOverlay&) = delete;
        PageOverlay& operator=(const PageOverlay&) = delete;

        void update(const NativeOverlayClient::Frame& frame) override;
        [[nodiscard]] GpuSurface getSurface() noexcept override;
        void release() noexcept override;

      private:
        int id;
        std::string canvas;
        std::int32_t width = 1;
        std::int32_t height = 1;
    };

    std::map<std::uint64_t, PageView*> pageViews;
    int nextOverlay = 1;
    bool listening = false;
};

} // namespace haylen::platform::web
