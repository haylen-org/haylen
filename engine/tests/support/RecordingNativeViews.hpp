#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/NativeOverlayClient.hpp"
#include "haylen/platform/NativeOverlayProvider.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewProvider.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#include "haylen/platform/NativeViewsProvider.hpp"

namespace haylen::test {

// The native views of the headless platform of the tests, which a test provides through `EngineFixture::Options::nativeViews`. A view of a name that the test added reports that it is ready inside the call that makes it, a view of the `texture` or the `stream` mode with the video stream of its plugin named after the view, and every other view fails there, as a plugin that added no such view does. Each view keeps the output whose window shows it, the last frame it took, its count of frames, its parameters with how often they changed, the input that it took, the moves of the focus that it heard and whether it was released, in storage that the next frame reuses. The views stack with overlays unless the test picks another stacking, and each overlay keeps its output, its last frame and a transparent surface of the size of its rectangle.
class RecordingNativeViews final : public platform::NativeViewsProvider {
  public:
    // One view that the engine made, which stays for the test to read after the engine released it.
    class View final : public platform::NativeViewProvider {
      public:
        View(platform::NativeViewsClient::Options asked, core::ContractCallback events);

        void update(const platform::NativeViewClient::Frame& frame) override;
        void setParams(std::string_view value) noexcept override;
        void pointer(const platform::NativeViewClient::Pointer& value) override;
        void key(const platform::NativeViewClient::Key& value) override;
        void text(std::string_view value) noexcept override;
        void focus(platform::NativeViewClient::FocusEntry entry) noexcept override;
        void blur() noexcept override;
        void release() noexcept override;

        // Reports what the platform would, such as the size that the content prefers or an event of the plugin.
        void report(const platform::NativeViewsClient::Event& event);

        [[nodiscard]] std::uint64_t getId() const noexcept {
            return id;
        }
        [[nodiscard]] const std::string& getView() const noexcept {
            return view;
        }
        [[nodiscard]] platform::NativeViewsClient::Mode getMode() const noexcept {
            return mode;
        }
        [[nodiscard]] const std::string& getParams() const noexcept {
            return params;
        }
        [[nodiscard]] std::size_t getParamChanges() const noexcept {
            return paramChanges;
        }

        // The output whose window shows the view, or 0 for the window of the app.
        [[nodiscard]] std::uint32_t getOutput() const noexcept {
            return output;
        }
        [[nodiscard]] const platform::NativeViewClient::Frame& getFrame() const noexcept {
            return frame;
        }
        [[nodiscard]] const std::vector<HaylenRect>& getTouchRegions() const noexcept {
            return touchRegions;
        }
        [[nodiscard]] const std::vector<platform::NativeViewClient::Pointer>& getPointers() const noexcept {
            return pointers;
        }
        [[nodiscard]] const std::vector<std::string>& getKeys() const noexcept {
            return keys;
        }
        [[nodiscard]] const std::string& getText() const noexcept {
            return typed;
        }
        [[nodiscard]] std::size_t getFrameCount() const noexcept {
            return frames;
        }

        // The moves of the focus that the view heard in their order: the entry of each focus, `first` or `last`, and `blur`.
        [[nodiscard]] const std::vector<std::string>& getFocusMoves() const noexcept {
            return focusMoves;
        }
        [[nodiscard]] bool isReleased() const noexcept {
            return released;
        }

      private:
        std::uint64_t id;
        std::string view;
        platform::NativeViewsClient::Mode mode;
        std::string params;
        std::uint32_t output;
        core::ContractCallback callback;
        platform::NativeViewClient::Frame frame;
        std::vector<HaylenRect> touchRegions;
        std::vector<platform::NativeViewClient::Pointer> pointers;
        std::vector<std::string> keys;
        std::string typed;
        std::vector<std::string> focusMoves;
        std::size_t frames = 0;
        std::size_t paramChanges = 0;
        bool released = false;
    };

    // One overlay that the engine opened, which stays for the test to read after the engine released it.
    class Overlay final : public platform::NativeOverlayProvider {
      public:
        explicit Overlay(std::uint32_t shown) noexcept : output(shown) {}

        void update(const platform::NativeOverlayClient::Frame& value) override;
        [[nodiscard]] platform::GpuSurface getSurface() noexcept override;
        void release() noexcept override;

        [[nodiscard]] const platform::NativeOverlayClient::Frame& getFrame() const noexcept {
            return frame;
        }
        [[nodiscard]] bool isReleased() const noexcept {
            return released;
        }

        // The output whose window shows the overlay, or 0 for the window of the app.
        [[nodiscard]] std::uint32_t getOutput() const noexcept {
            return output;
        }

      private:
        std::uint32_t output;
        platform::NativeOverlayClient::Frame frame;
        bool released = false;
    };

    // Lets views of the name be made.
    void addView(std::string name) {
        names.push_back(std::move(name));
    }

    void setStacking(platform::NativeViewsClient::Stacking value) noexcept {
        stacking = value;
    }

    [[nodiscard]] platform::NativeViewsClient::Stacking getStacking() noexcept override {
        return stacking;
    }

    [[nodiscard]] platform::NativeOverlayClient openOverlay(std::uint32_t output) override;
    [[nodiscard]] platform::NativeViewClient create(HaylenCallback events, const platform::NativeViewsClient::Options& options) override;

    // The overlays in the order the engine opened them, released ones included.
    [[nodiscard]] const std::vector<std::unique_ptr<Overlay>>& getOverlays() const noexcept {
        return overlays;
    }

    // The views in the order the engine made them, released ones included.
    [[nodiscard]] const std::vector<std::unique_ptr<View>>& getViews() const noexcept {
        return views;
    }

    // The view that the engine made last, which throws when it made none, so a test never reads a view that is missing.
    [[nodiscard]] View& getLast() const;

  private:
    std::vector<std::string> names;
    std::vector<std::unique_ptr<View>> views;
    std::vector<std::unique_ptr<Overlay>> overlays;
    platform::NativeViewsClient::Stacking stacking = platform::NativeViewsClient::Stacking::Overlays;
};

} // namespace haylen::test
