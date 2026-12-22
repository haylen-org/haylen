#pragma once

#include <TargetConditionals.h>

#include <cstdint>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/NativeOverlayClient.hpp"
#include "haylen/platform/NativeOverlayProvider.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewProvider.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#include "haylen/platform/NativeViewsProvider.hpp"
#import "haylen/platform/apple/HaylenViews.h"
#import "runtime/apple/HaylenNativeOverlayView.h"
#import "runtime/apple/HaylenNativeViewHost.h"
#import "runtime/apple/HaylenNativeViewsLayer.h"

namespace haylen::platform::apple {

// The native views of Apple platforms, which the runtime provides as `haylen.platform.NativeViews`. Each view of the `layered` mode is the view that the factory of a plugin makes, held by a host in a layer that lies right over the content of the window of the app, or of the window of the output of its GUI, and under the elements of screen readers and the overlays of plugins, so the view takes the place, the clip, the rounded corners, the opacity and the transform of its node. The Metal device draws the content of the GUIs over a view into a Metal layer right over it, and a view of the `stream` mode shows only as the picture that its node draws from the video stream that its plugin names. Everything runs on the main thread, which is the frame thread.
class NativeViews final : public NativeViewsProvider {
  public:
    // The distance in points that a drag travels on a `cooperative` view before an area of the GUI around it takes it, the slop of the scroll areas of the UI.
    static constexpr double kSlop = 12.0;

    [[nodiscard]] NativeViewsClient::Stacking getStacking() noexcept override;
    [[nodiscard]] NativeOverlayClient openOverlay(std::uint32_t output) override;
    [[nodiscard]] NativeViewClient create(HaylenCallback events, const NativeViewsClient::Options& options) override;

    // Returns the copy of the factory that the views keep, which names it to `removeFactory`.
    HaylenViewFactory addFactory(NSString* plugin, NSString* name, HaylenViewFactory factory);

    // Removes the factory of the view while it is the one that `addFactory` kept, so a later factory of the view stays.
    void removeFactory(NSString* plugin, NSString* name, HaylenViewFactory factory);

    // Lies over the content of the window from now on, right over the view that the GPU device draws into, before the runtime lays anything else over it.
#if TARGET_OS_OSX
    void attach(NSView* content);
#else
    void attach(UIView* content);
#endif

    // Holds the views and the overlays of the GUIs on an output in a layer over the content of the window of the output from now on, or lets that layer go with the window.
#if TARGET_OS_OSX
    void attachOutput(std::uint32_t output, NSView* content);
#else
    void attachOutput(std::uint32_t output, UIView* content);
#endif
    void detachOutput(std::uint32_t output);

    // The layer of the window of the app, or of the window of the output of that number, or nil while the output has no window.
    [[nodiscard]] HaylenNativeViewsLayer* findLayer(std::uint32_t output) const noexcept;

    // Gathers what the views and their overlays change in the window during the frame into one transaction of Core Animation, which the drawables of a frame that the GPU device presents with the window join, so the views move in the frame that draws the GUIs around them.
    void openTransaction();

    // Commits the transaction of the frame once the frame ended or the app stopped.
    void commitTransaction();

    // The layer that holds the hosts of the views, which the screen readers reach inside the elements of their nodes.
    [[nodiscard]] HaylenNativeViewsLayer* getLayer() const noexcept {
        return layer;
    }

  private:
    static constexpr const char* kWindowMissing = "The output of the GUI has no window that shows native views, since it closed.";

    // The layer of the window of one output.
    struct OutputLayer {
        std::uint32_t output = 0;
        HaylenNativeViewsLayer* layer = nil;
    };

    // Finds the layer of a view or an overlay, which throws while the output has no window.
    [[nodiscard]] HaylenNativeViewsLayer* getLayer(std::uint32_t output) const;

    // One view of a node, which ends once the node releases it.
    class HostView final : public NativeViewProvider {
      public:
        HostView(NativeViews& owner, HaylenNativeViewHost* value);
        ~HostView() override;

        HostView(const HostView&) = delete;
        HostView& operator=(const HostView&) = delete;

        void update(const NativeViewClient::Frame& frame) override;
        void setParams(std::string_view params) noexcept override;
        void pointer(const NativeViewClient::Pointer& pointer) override;
        void key(const NativeViewClient::Key& key) override;
        void text(std::string_view text) noexcept override;
        void focus(NativeViewClient::FocusEntry entry) noexcept override;
        void blur() noexcept override;
        void release() noexcept override;

      private:
        [[nodiscard]] static NSMutableDictionary<NSString*, id>* describe(const NativeViewClient::Modifiers& held);

        NativeViews& views;
        HaylenNativeViewHost* host;
    };

    // One overlay, a Metal layer right over the view of its layer.
    class HostOverlay final : public NativeOverlayProvider {
      public:
        HostOverlay(NativeViews& owner, HaylenNativeViewsLayer* holder, HaylenNativeOverlayView* value);
        ~HostOverlay() override;

        HostOverlay(const HostOverlay&) = delete;
        HostOverlay& operator=(const HostOverlay&) = delete;

        void update(const NativeOverlayClient::Frame& frame) override;
        [[nodiscard]] GpuSurface getSurface() noexcept override;
        void release() noexcept override;

      private:
        NativeViews& views;
        HaylenNativeViewsLayer* layer;
        HaylenNativeOverlayView* view;
        std::int32_t width = 1;
        std::int32_t height = 1;
    };

    HaylenNativeViewsLayer* layer = [[HaylenNativeViewsLayer alloc] initWithFrame:CGRectZero];
    std::vector<OutputLayer> outputs;
    NSMutableDictionary<NSArray<NSString*>*, HaylenViewFactory>* factories = [NSMutableDictionary dictionary];
    bool transacting = false;
};

} // namespace haylen::platform::apple
