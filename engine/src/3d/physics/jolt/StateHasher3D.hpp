#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/StateRecorder.h>

#include <cstddef>
#include <cstdint>

#include "haylen/core/Fnv1a.hpp"

namespace haylen::physics3d::jolt {

// Hashes the bytes of the state that a world saves with FNV-1a as Jolt writes them, so a state hash allocates nothing and covers every body, contact and constraint the world advances.
class StateHasher3D final : public JPH::StateRecorder {
  public:
    void WriteBytes(const void* data, std::size_t size) noexcept override;

    // Saving never reads, so a read only marks the recorder failed.
    void ReadBytes(void* data, std::size_t size) noexcept override;
    [[nodiscard]] bool IsEOF() const noexcept override {
        return true;
    }
    [[nodiscard]] bool IsFailed() const noexcept override {
        return failed;
    }

    [[nodiscard]] std::uint64_t getHash() const noexcept {
        return hash.getValue();
    }

  private:
    core::Fnv1a<std::uint64_t> hash;
    bool failed = false;
};

} // namespace haylen::physics3d::jolt
