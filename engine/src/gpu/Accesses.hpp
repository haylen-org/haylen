#pragma once

#include <cstdint>

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// A set of the ways in which the commands of a device use a buffer or a mip level of a storage image, which the state of each one keeps between the commands of a frame and from which Vulkan and Direct3D 12 derive their barriers. Draws read vertices and indices, uniform blocks and the storage buffers and textures of their stages, indirect draws and dispatches read their arguments, dispatches read and write, and copies read and write between passes.
struct Accesses {
    enum class Kind : std::uint8_t {
        VertexInput,
        Indirect,
        Uniform,
        ShaderRead,
        ComputeRead,
        ComputeWrite,
        CopyRead,
        CopyWrite,
    };

    std::uint16_t bits = 0;

    [[nodiscard]] static constexpr Accesses of(Kind kind) noexcept {
        return {static_cast<std::uint16_t>(1U << static_cast<unsigned>(kind))};
    }

    // Every read that the usages of a buffer allow, which the commands after a write may make.
    [[nodiscard]] static constexpr Accesses readsOf(const Device::BufferUsage& usage) noexcept {
        Accesses reads;
        if (usage.vertex || usage.index) {
            reads = reads | of(Kind::VertexInput);
        }

        if (usage.indirect) {
            reads = reads | of(Kind::Indirect);
        }

        if (usage.uniform) {
            reads = reads | of(Kind::Uniform) | of(Kind::ComputeRead);
        }

        if (usage.storage) {
            reads = reads | of(Kind::ShaderRead) | of(Kind::ComputeRead);
        }

        if (usage.copySource) {
            reads = reads | of(Kind::CopyRead);
        }

        return reads;
    }

    // Every read of a storage image: the textures of draws and dispatches, the storage image slots of later dispatches and the copies of its readbacks and mip levels.
    [[nodiscard]] static constexpr Accesses readsOfStorageImage() noexcept {
        return of(Kind::ShaderRead) | of(Kind::ComputeRead) | of(Kind::CopyRead);
    }

    [[nodiscard]] constexpr bool has(Kind kind) const noexcept {
        return (bits & of(kind).bits) != 0;
    }

    [[nodiscard]] constexpr bool contains(Accesses other) const noexcept {
        return (bits & other.bits) == other.bits;
    }

    [[nodiscard]] constexpr bool isEmpty() const noexcept {
        return bits == 0;
    }

    [[nodiscard]] constexpr bool hasWrites() const noexcept {
        return has(Kind::ComputeWrite) || has(Kind::CopyWrite);
    }

    friend constexpr Accesses operator|(Accesses first, Accesses second) noexcept {
        return {static_cast<std::uint16_t>(first.bits | second.bits)};
    }

    friend constexpr bool operator==(Accesses, Accesses) = default;
};

} // namespace haylen::gpu
