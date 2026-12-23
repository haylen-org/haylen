#include "3d/particles/GpuSimulation3D.hpp"

#include <algorithm>
#include <bit>

#include "3d/particles/EmitterCheck3D.hpp"
#include "haylen/3d/graphics/Copies3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/WrittenCopies3D.hpp"
#include "haylen/3d/particles/HeightField3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::particles3d {

GpuSimulation3D::GpuSimulation3D(graphics::Device& device, graphics::FrameComposer& composer, const graphics3d::Shaders3D& shaders) : refusal(graphics::ComputePrograms::getRefusal(device.getGpu().getCapabilities(), kNeeds)), programs(device, composer, "particles3d", getNames(), [&shaders] { return shaders.get("particles3d"); }) {
    // The grounds went with a lost device, so the next emitter that asks for one makes it again.
    // clang-format off
    device.follow({.refill = [this] {
        grounds.clear();
        noGround = {};
    }}, following.getLifetime());
    // clang-format on
}

GpuSimulation3D::~GpuSimulation3D() = default;

std::vector<std::string_view> GpuSimulation3D::getNames() {
    std::vector<std::string_view> names;
    for (const auto& named : core::EnumNames<Program>::kNames) {
        names.push_back(named.first);
    }

    return names;
}

void GpuSimulation3D::noteCpuSimulation() {
    if (noted || !refusal) {
        return;
    }

    noted = true;
    core::Log::warning("The emitters of 3D particles that ask for the simulation \"gpu\" simulate on the CPU, since {}.", *refusal);
}

// The copies take the most bytes of every buffer that holds something of each particle.
std::size_t GpuSimulation3D::getMaxParticles() const noexcept {
    if (refusal) {
        return graphics3d::Copies3D::kMaxCount;
    }

    return std::min(EmitterCheck3D::kMaxGpuParticles, programs.getDevice().getGpu().getCapabilities().maxStorageBufferSize / graphics3d::WrittenCopies3D::kRecordSize);
}

void GpuSimulation3D::noteFewerParticles(std::size_t asked) {
    if (notedFewer) {
        return;
    }

    notedFewer = true;
    core::Log::warning("An emitter of 3D particles asks for {} particles and holds {}, the most that the {} simulates on this device.", asked, getMaxParticles(), refusal ? "CPU" : "GPU");
}

graphics::Buffer GpuSimulation3D::makeGround(std::span<const std::uint32_t> words) {
    return programs.getDevice().createBuffer(std::as_bytes(words), {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-particles3d-ground", .announcesLoss = false});
}

// The header of a ground names its samples, its offset, its scale and whether it has holes, as `particles3d_ground` reads them.
std::array<std::uint32_t, GpuSimulation3D::kGroundHeader> GpuSimulation3D::makeGroundHeader(const physics3d::CollisionShape3D::HeightField& field) noexcept {
    // clang-format off
    return {
        static_cast<std::uint32_t>(field.sampleCount),
        std::bit_cast<std::uint32_t>(field.offset.x), std::bit_cast<std::uint32_t>(field.offset.y), std::bit_cast<std::uint32_t>(field.offset.z),
        std::bit_cast<std::uint32_t>(field.scale.x), std::bit_cast<std::uint32_t>(field.scale.y), std::bit_cast<std::uint32_t>(field.scale.z),
        field.holes.empty() ? 0U : 1U,
    };
    // clang-format on
}

// Only the offset of a field changes, which its header holds, so a field that moved writes the header alone.
const graphics::Buffer& GpuSimulation3D::getGround(const std::shared_ptr<const HeightField3D>& heights) {
    if (!heights) {
        if (!noGround.isValid()) {
            noGround = makeGround(std::array<std::uint32_t, kGroundHeader>{});
        }

        return noGround;
    }

    const physics3d::CollisionShape3D::HeightField& field = heights->getField();
    const std::array<std::uint32_t, kGroundHeader> header = makeGroundHeader(field);
    std::erase_if(grounds, [](const Ground& ground) { return ground.heights.expired(); });
    const auto found = std::ranges::find_if(grounds, [&heights](const Ground& ground) { return ground.heights.lock() == heights; });
    if (found == grounds.end()) {
        const std::size_t samples = field.heights.size();
        std::vector<std::uint32_t> words(kGroundHeader + samples + (samples + 31) / 32, 0U);
        std::ranges::copy(header, words.begin());
        for (std::size_t sample = 0; sample < samples; ++sample) {
            words[kGroundHeader + sample] = std::bit_cast<std::uint32_t>(field.heights[sample]);
        }

        for (const std::uint32_t hole : field.holes) {
            words[kGroundHeader + samples + hole / 32] |= 1U << (hole % 32);
        }

        grounds.push_back({.heights = heights, .buffer = makeGround(words), .offset = field.offset});
        return grounds.back().buffer;
    }

    if (found->offset != field.offset) {
        programs.getDevice().writeBuffer(found->buffer, 0, std::as_bytes(std::span(header)));
        found->offset = field.offset;
    }

    return found->buffer;
}

} // namespace haylen::particles3d
