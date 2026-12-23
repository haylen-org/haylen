#pragma once

#include <compare>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/Fnv1a.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The key of a program or a pipeline by what it is made from, the same in every run of an app on every machine, by which a device names what it keeps between runs. A program is its code, the constants and the names that the device compiles it with, and a pipeline is its program with every part of its description but its label, and a device that resolves the swapchain into a format and a sample count mixes both in itself. Two hashes of 64 bits that start apart make the key, so two pipelines of an app never share one.
class PipelineKey final {
  public:
    // The two hashes, as a file of keys holds them.
    struct Words {
        std::uint64_t first = 0;
        std::uint64_t second = 0;
    };

    PipelineKey() noexcept = default;
    explicit PipelineKey(const Words& words) noexcept : first(words.first), second(words.second) {}

    [[nodiscard]] static PipelineKey ofProgram(const Device::ProgramDesc& desc) noexcept;
    [[nodiscard]] static PipelineKey ofPipeline(const PipelineKey& program, const Device::PipelineDesc& desc) noexcept;

    void mix(std::uint64_t value) noexcept;

    // Mixes the count of the bytes and then the bytes, so two texts in a row never read as one text cut elsewhere.
    void mix(std::span<const std::byte> bytes) noexcept;
    void mix(std::string_view text) noexcept;

    [[nodiscard]] Words getWords() const noexcept {
        return {.first = first, .second = second};
    }

    // The key in 32 hexadecimal digits.
    [[nodiscard]] std::string toText() const;

    friend auto operator<=>(const PipelineKey&, const PipelineKey&) noexcept = default;

  private:
    static constexpr std::uint64_t kFirst = core::Fnv1a<std::uint64_t>::kOffsetBasis;
    static constexpr std::uint64_t kSecond = 0x9E3779B97F4A7C15ULL;

    [[nodiscard]] static std::uint64_t step(std::uint64_t hash, std::uint64_t value) noexcept;
    void mix(const Device::StageCode& stage) noexcept;
    void mix(const Device::Blend& blend) noexcept;
    void mix(const Device::StencilFace& face) noexcept;
    template <typename Value> void mixNumber(Value value) noexcept {
        mix(static_cast<std::uint64_t>(value));
    }

    std::uint64_t first = kFirst;
    std::uint64_t second = kSecond;
};

} // namespace haylen::gpu
