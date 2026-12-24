#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>

#include "gpu/ImageRules.hpp"
#include "gpu/LentDevice.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/DeviceCapabilities.hpp"
#include "haylen/gpu/GraphicsDeviceClient.hpp"
#include "haylen/gpu/GraphicsPacerClient.hpp"
#include "haylen/gpu/NativeInteropClient.hpp"

namespace haylen::graphics {

class Device;
class FrameComposer;

// The GPU device that draws the app, which `haylen.gpu.Device` hands plugins. Every call reaches the device that the engine draws through at that moment, so a plugin keeps the object while a device replaces a lost one. Its passes, debug groups and native scopes go through the engine, which ends those that a plugin leaves open in a frame that fails. What the frame writes into images goes in one call of the engine, so the writes of a plugin join it, and passes and mip levels wait for it. The frame and the window belong to the engine, so the calls that end, present or pace a frame fail.
class CurrentDevice final : public gpu::LentDevice {
  public:
    CurrentDevice(Device& device, FrameComposer& composer) noexcept : graphics(device), frames(composer) {}

    // Lets go of the surfaces that plugins added and left.
    void removeSurfaces();

    // Forgets the surfaces and the images that a lost device took with it.
    void forgetObjects() noexcept;

    [[nodiscard]] gpu::DeviceCapabilities getCapabilities() noexcept override;
    [[nodiscard]] gpu::NativeInteropClient::Scope beginNativeScope(std::span<const HaylenGpuNativeInteropUse> uses) override;
    void endNativeScope(std::span<const HaylenGpuNativeInteropUse> left) override;
    void continueHandles(std::uint32_t losses, std::uint64_t slots) noexcept override;
    [[nodiscard]] HaylenHandle makeImage(const gpu::GraphicsDeviceClient::ImageOptions& options) override;
    void destroyImage(HaylenHandle image) noexcept override;
    void writeImages(std::span<const HaylenGpuGraphicsDeviceImageWrite> writes) override;
    void generateMipmaps(HaylenHandle image) override;
    void beginPass(const gpu::GraphicsDeviceClient::PassOptions& options) override;
    void endPass() override;
    void beginOcclusionQuery(std::int32_t index) override;
    void endOcclusionQuery() override;
    void beginBundle(const gpu::GraphicsDeviceClient::BundleOptions& options) override;
    [[nodiscard]] HaylenHandle endBundle() override;
    void beginComputePass(std::string_view label) override;
    void endComputePass() override;
    void pushDebugGroup(std::string_view name) override;
    void popDebugGroup() override;
    void commit() override;
    void presentWithWindow() override;
    void waitForDisplay() override;
    [[nodiscard]] bool paceWindow(std::int32_t framesPerSecond, gpu::GraphicsPacerClient pacer) override;
    void resizeSurface(std::int32_t surface, const gpu::GraphicsDeviceClient::Size& size) override;
    void detachSurface() override;
    void attachSurface(const gpu::GraphicsDeviceClient::Surface& surface) override;
    void removeSurface(std::int32_t surface) override;
    void release() noexcept override;

  protected:
    [[nodiscard]] gpu::Device& getDevice() const noexcept override;

  private:
    [[noreturn]] static void refuse(std::string_view function);
    void requireAdded(std::int32_t surface) const;

    // Refuses a call that draws before the frame wrote its images.
    void requireRendering(std::string_view function) const;

    Device& graphics;
    FrameComposer& frames;

    // The names of the open debug groups by their depth, which the composer reads until each group ends.
    std::deque<std::string> groups;

    // The images that plugins made, by which a write is checked as the plugin asks for it.
    std::unordered_map<HaylenHandle, gpu::ImageRules::Description> images;
};

} // namespace haylen::graphics
