#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/WaterCaustics3D.hpp"
#include "haylen/3d/graphics/Water3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/ComputePrograms.hpp"
#include "haylen/graphics/TextureSimulation.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

class Shaders3D;

// What the waters of the render worlds of an engine share: the compute programs of the shader package `waterwaves3d`, which make the short waves of a sea, the shaders `waterwake3d` and `watercaustics3d`, which run the wakes and draw the caustics, and the count of the frames, by which a water moves once in each. A device without what a part needs draws the water without it, which the first water that asks for the part logs once.
class WaterKit3D final {
  public:
    // The compute programs of the short waves, in the order that they run.
    enum class Program : std::uint8_t {
        Seed,
        Advance,
        Transform,
        Maps,
        Reduce,
    };

    // The invocations of a workgroup of every program.
    static constexpr int kWorkgroupSize = 64;

    WaterKit3D(graphics::Device& device, graphics::FrameComposer& composer, const Shaders3D& shaderPackages);

    // Lets go of the device, the shaders and the programs, before they end. Water that a script still holds moves no more.
    void stop() noexcept;
    [[nodiscard]] bool isRunning() const noexcept {
        return programs.has_value();
    }

    // The sentence that says why the device draws the water without the part, or nothing when it draws it.
    [[nodiscard]] const std::optional<std::string>& getRefusal(Water3D::Feature feature) const noexcept {
        return refusals[static_cast<std::size_t>(feature)];
    }

    // Logs the refusal of the part once.
    void noteRefusal(Water3D::Feature feature);

    // The sentences that say why this device draws no water that transmits light, whose view the reflections of the screen search, and no mirrored world, each empty where it does.
    [[nodiscard]] std::string_view getScreenRefusal() const noexcept {
        return screenRefusal;
    }
    [[nodiscard]] std::string_view getMirrorRefusal() const noexcept {
        return mirrorRefusal;
    }

    // Logs why a water mirrors the sky alone, once.
    void noteReflections(std::string_view refusal);

    // The sentence that says why a water of a world that shows the caustics of another one shows none, and its line in the log, once.
    static constexpr std::string_view kOutshone = "The water draws no caustics, since its world shows those of another water already. Turn the \"caustics\" of the other one off first.";
    void noteOutshone();

    // The most texels along a side of a texture of the device.
    [[nodiscard]] int getMaxTextureSize() const noexcept {
        return maxTextureSize;
    }

    // Whether the programs compiled. The first call starts the compiles in the background, once the shaders of 3D were read, and a frame whose water waits for them is incomplete. Throws `std::runtime_error` with the sentence of a program that does not compile.
    [[nodiscard]] bool isReady();

    // Whether the shaders of 3D were read, which `makeWake` and `makeCaustics` need. A frame whose water waits for them is incomplete.
    [[nodiscard]] bool hasShaders();

    // Makes the simulation of a wake of so many texels along a side, whose water stands still.
    [[nodiscard]] graphics::TextureSimulation makeWake(int side) const;

    // Makes the picture of the caustics of so many texels along a side of a square of so many meters.
    [[nodiscard]] WaterCaustics3D makeCaustics(int side, float area) const;

    // Ends the frame of the programs, and tells whether a water of the last frame waited for them.
    void endFrame() noexcept;
    [[nodiscard]] bool isWaiting() const noexcept {
        return waited;
    }

    [[nodiscard]] graphics::ComputePrograms& getPrograms() noexcept {
        return *programs;
    }
    [[nodiscard]] const graphics::ComputeProgram& getProgram(Program program) {
        return programs->get(static_cast<std::size_t>(program));
    }

  private:
    static constexpr std::size_t kFeatures = core::EnumNames<Water3D::Feature>::kNames.size();

    [[nodiscard]] static std::optional<std::string> findDetailRefusal(const gpu::Device::Capabilities& capabilities);
    [[nodiscard]] static std::optional<std::string> findWakeRefusal(const gpu::Device::Capabilities& capabilities);
    [[nodiscard]] static std::optional<std::string> findCausticsRefusal(const gpu::Device::Capabilities& capabilities);
    [[nodiscard]] static std::optional<std::string> findUnderwaterRefusal(const gpu::Device::Capabilities& capabilities);
    [[nodiscard]] static std::string_view findScreenRefusal(const gpu::Device::Capabilities& capabilities);
    [[nodiscard]] static std::string_view findMirrorRefusal(const gpu::Device::Capabilities& capabilities);
    [[nodiscard]] static std::vector<std::string_view> getNames();

    std::array<std::optional<std::string>, kFeatures> refusals;
    std::array<bool, kFeatures> noted{};
    bool outshoneNoted = false;
    std::string_view screenRefusal;
    std::string_view mirrorRefusal;
    int maxTextureSize = 0;
    const Shaders3D* shaders = nullptr;
    std::optional<graphics::ComputePrograms> programs;
    bool waiting = false;
    bool waited = false;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::WaterKit3D::Program> : EnumTable<haylen::graphics3d::WaterKit3D::Program> {
    static constexpr std::array<Entry, 5> kNames{{{"seed", Value::Seed}, {"advance", Value::Advance}, {"transform", Value::Transform}, {"maps", Value::Maps}, {"reduce", Value::Reduce}}};
};

} // namespace haylen::core
