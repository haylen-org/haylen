#pragma once

#include <android/native_window.h>
#include <jni.h>

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/NativeOverlayClient.hpp"
#include "haylen/platform/NativeOverlayProvider.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewProvider.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#include "haylen/platform/NativeViewsProvider.hpp"
#include "runtime/android/Jni.hpp"
#include "runtime/android/Runtime.hpp"

namespace haylen::platform::android {

// The native views of Android, which the runtime provides as `haylen.platform.NativeViews`. Each view is the view that the factory of a plugin makes, which `dev.haylen.HaylenNativeViews` holds on the main thread in a layer right over the surface of the app, and which follows the place, the clip, the rounded corners, the opacity and the transform of its node. The calls of a frame reach the main thread together once the frame ended, and what the views tell the engine waits until then too, so every event reaches the engine on the frame thread. A device of Vulkan draws the content of the GUIs over a view into a transparent `TextureView` right over it, while the context of OpenGL ES draws without alpha, so the views lie over everything that the GUIs draw there. A view of the `texture` mode draws into a video stream of its plugin whenever it changes.
class NativeViews final : public NativeViewsProvider {
  public:
    NativeViews(std::shared_ptr<Jni> value, std::shared_ptr<Runtime> owner);

    [[nodiscard]] NativeViewsClient::Stacking getStacking() noexcept override;
    [[nodiscard]] NativeOverlayClient openOverlay(std::uint32_t output) override;
    [[nodiscard]] NativeViewClient create(HaylenCallback events, const NativeViewsClient::Options& options) override;

    // Takes what a view told the engine from any thread, as `HaylenNativeViews.nativeEvent` hands it, which reaches the view once the frame ends.
    void receiveEvent(JNIEnv& env, std::uint64_t view, NativeViewsClient::EventKind kind, float width, float height, jbyteArray name, jbyteArray data, jbyteArray code, jbyteArray message);

    // Takes the surface of an overlay, which Java hands over while `openOverlay` calls it, on the frame thread.
    void receiveOverlaySurface(JNIEnv& env, jobject surface);

  private:
    // One view, which ends once its node releases it.
    class HostView final : public NativeViewProvider {
      public:
        HostView(NativeViews& owner, std::uint64_t value, HaylenCallback events);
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

        void report(const NativeViewsClient::Event& event) const;

      private:
        // The values of a frame in the order that Java reads them: the rectangle, the linear part and the translation of the transform, the clip, the radii and the opacity.
        static constexpr std::size_t kFrameValues = 19;

        NativeViews& views;
        std::uint64_t id;
        core::ContractCallback listener;
        std::array<float, kFrameValues> values{};
        bool visible = false;
        std::uint32_t layer = 0;
        bool dragsHorizontally = false;
        bool dragsVertically = false;
        bool placed = false;

        // The touch regions of the frame as four numbers each, in storage that the next frame reuses.
        std::vector<float> regions;
        std::vector<float> nextRegions;
    };

    // One overlay, a `TextureView` over the view of its layer, whose surface the device of Vulkan draws into.
    class HostOverlay final : public NativeOverlayProvider {
      public:
        HostOverlay(NativeViews& owner, std::uint64_t value, ANativeWindow* surface);
        ~HostOverlay() override;

        HostOverlay(const HostOverlay&) = delete;
        HostOverlay& operator=(const HostOverlay&) = delete;

        void update(const NativeOverlayClient::Frame& frame) override;
        [[nodiscard]] GpuSurface getSurface() noexcept override;
        void release() noexcept override;

      private:
        NativeViews& views;
        std::uint64_t id;
        ANativeWindow* window;
        std::int32_t width = 1;
        std::int32_t height = 1;
    };

    // What a view told the engine, kept until the frame ends.
    struct Arrival {
        std::uint64_t view = 0;
        NativeViewsClient::EventKind kind{};
        float width = 0.0F;
        float height = 0.0F;
        std::string name;
        std::string data;
        std::string code;
        std::string message;
    };

    // Hands the events that arrived to their views and the calls of the frame to the main thread, once a frame of the engine ended.
    static void hearPlayer(const core::EmbeddingClient::Report& report);
    void finishFrame();

    [[nodiscard]] std::string describe(const NativeViewClient::Pointer& pointer) const;
    [[nodiscard]] std::string describe(const NativeViewClient::Key& key) const;
    [[nodiscard]] static core::Json describe(const NativeViewClient::Modifiers& held);

    std::shared_ptr<Jni> jni;
    std::shared_ptr<Runtime> runtime;
    Jni::Method createMethod;
    Jni::Method updateMethod;
    Jni::Method paramsMethod;
    Jni::Method pointerMethod;
    Jni::Method keyMethod;
    Jni::Method typedMethod;
    Jni::Method focusMethod;
    Jni::Method blurMethod;
    Jni::Method releaseMethod;
    Jni::Method openOverlayMethod;
    Jni::Method updateOverlayMethod;
    Jni::Method releaseOverlayMethod;
    Jni::Method commitMethod;

    // The key code of Android for each key of the app, by its place among the keys.
    std::array<std::int32_t, core::EnumNames<input::Key>::kNames.size()> keyCodes{};

    std::map<std::uint64_t, HostView*> hostViews;
    std::uint64_t nextOverlay = 1;
    ANativeWindow* openedSurface = nullptr;
    bool listening = false;

    std::mutex arrivalsLock;
    std::vector<Arrival> arrivals;
    std::vector<Arrival> delivering;
};

} // namespace haylen::platform::android
