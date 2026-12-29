#pragma once

#include <cstddef>
#include <memory>
#include <span>
#include <vector>

namespace haylen::gpu::direct3d {

// The bytecode of a shader stage in memory of the engine, which the frame thread and the threads that compile pipelines share. The blobs of the compiler of Direct3D count their references without a lock, so two threads that hold one free it while either still reads it, and no blob leaves the function that compiled it.
class Bytecode final {
  public:
    Bytecode() noexcept = default;

    explicit Bytecode(std::span<const std::byte> code) : bytes(std::make_shared<const std::vector<std::byte>>(code.begin(), code.end())) {}

    [[nodiscard]] bool isEmpty() const noexcept {
        return bytes == nullptr;
    }

    [[nodiscard]] const std::byte* getData() const noexcept {
        return bytes->data();
    }

    [[nodiscard]] std::size_t getSize() const noexcept {
        return bytes->size();
    }

  private:
    std::shared_ptr<const std::vector<std::byte>> bytes;
};

} // namespace haylen::gpu::direct3d
