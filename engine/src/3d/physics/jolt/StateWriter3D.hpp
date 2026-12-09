#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/StateRecorder.h>

#include <cstddef>
#include <vector>

namespace haylen::physics3d::jolt {

// Appends the bytes of the state that a world saves to a vector, which keeps its storage from one save to the next.
class StateWriter3D final : public JPH::StateRecorder {
  public:
    explicit StateWriter3D(std::vector<std::byte>& target) noexcept : bytes(target) {}

    void WriteBytes(const void* data, std::size_t size) override;

    // Saving never reads, so a read only marks the writer failed.
    void ReadBytes(void* data, std::size_t size) noexcept override;
    [[nodiscard]] bool IsEOF() const noexcept override {
        return true;
    }
    [[nodiscard]] bool IsFailed() const noexcept override {
        return failed;
    }

  private:
    std::vector<std::byte>& bytes;
    bool failed = false;
};

} // namespace haylen::physics3d::jolt
