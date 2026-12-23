#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/ComputePrograms.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

class Shaders3D;

// What the waters of the render worlds of an engine share: the compute programs of the shader package `waterwaves3d`, which make the short waves of a sea, and the count of the frames, by which a water moves once in each. A device without what the programs need draws the long waves alone, which the first water that asks for more logs once.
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

    // Why the device makes no short waves, in words that end a sentence after "since", or nothing when it makes them.
    [[nodiscard]] const std::optional<std::string>& getRefusal() const noexcept {
        return refusal;
    }

    // Logs once that a sea of a wind draws its long waves alone, with the reason.
    void noteLongWaves();

    // Whether the programs compiled. The first call starts the compiles in the background, once the shaders of 3D were read, and a frame whose water waits for them is incomplete. Throws `std::runtime_error` with the sentence of a program that does not compile.
    [[nodiscard]] bool isReady();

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
    [[nodiscard]] static std::optional<std::string> findRefusal(const gpu::Device::Capabilities& capabilities);
    [[nodiscard]] static std::vector<std::string_view> getNames();

    std::optional<std::string> refusal;
    const Shaders3D* shaders = nullptr;
    std::optional<graphics::ComputePrograms> programs;
    bool waiting = false;
    bool waited = false;
    bool noted = false;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::WaterKit3D::Program> : EnumTable<haylen::graphics3d::WaterKit3D::Program> {
    static constexpr std::array<Entry, 5> kNames{{{"seed", Value::Seed}, {"advance", Value::Advance}, {"transform", Value::Transform}, {"maps", Value::Maps}, {"reduce", Value::Reduce}}};
};

} // namespace haylen::core
