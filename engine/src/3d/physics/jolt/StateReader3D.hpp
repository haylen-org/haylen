#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/StateRecorder.h>

#include <cstddef>
#include <span>

namespace haylen::physics3d::jolt {

// Reads the bytes of a state that the world saved, and marks itself failed when a read reaches past their end.
class StateReader3D final : public JPH::StateRecorder {
  public:
    explicit StateReader3D(std::span<const std::byte> source) noexcept : bytes(source) {}

    void ReadBytes(void* data, std::size_t size) noexcept override;

    // Reading never writes, so a write only marks the reader failed.
    void WriteBytes(const void* data, std::size_t size) noexcept override;
    [[nodiscard]] bool IsEOF() const noexcept override {
        return offset >= bytes.size();
    }
    [[nodiscard]] bool IsFailed() const noexcept override {
        return failed;
    }

  private:
    std::span<const std::byte> bytes;
    std::size_t offset = 0;
    bool failed = false;
};

} // namespace haylen::physics3d::jolt
