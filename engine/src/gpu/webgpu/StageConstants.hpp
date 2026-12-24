#pragma once

#include <webgpu/webgpu.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

namespace haylen::gpu::webgpu {

// The pipeline constants of one stage, which set to true the overrides of its module that a program sets, each named by the decimal text of its id. WebGPU refuses a constant that the module does not declare, and the shader compiler keeps in the module of a stage only the overrides that the stage reads, so a stage takes the constants of its program that its module declares. The entries point into the object, which therefore stays where it was made.
class StageConstants final {
  public:
    static constexpr std::size_t kMaxConstants = std::numeric_limits<std::uint64_t>::digits;

    StageConstants() = default;
    StageConstants(const StageConstants&) = delete;
    StageConstants& operator=(const StageConstants&) = delete;

    // The ids of the overrides that the WGSL text of a module declares, as bits, which the shader compiler writes as `@id(<id>) override`.
    [[nodiscard]] static std::uint64_t findOverrides(std::string_view code) noexcept;

    void set(std::uint64_t constants) noexcept;

    [[nodiscard]] std::span<const WGPUConstantEntry> getEntries() const noexcept {
        return {entries.data(), count};
    }

  private:
    static constexpr std::string_view kIdAttribute = "@id(";
    static constexpr std::string_view kOverride = "override";

    std::array<std::array<char, 2>, kMaxConstants> keys{};
    std::array<WGPUConstantEntry, kMaxConstants> entries{};
    std::size_t count = 0;
};

} // namespace haylen::gpu::webgpu
