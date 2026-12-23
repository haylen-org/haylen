#pragma once

#include <d3d12.h>

#include <cstddef>
#include <cstring>
#include <type_traits>
#include <vector>

namespace haylen::gpu::d3d12 {

// The stream of parts that describes a pipeline to `ID3D12Device2::CreatePipelineState`, which takes the parts that a `D3D12_GRAPHICS_PIPELINE_STATE_DESC` has no room for, such as view instancing. Each part starts at the alignment of a pointer with the number of its type, and its value follows at the alignment of the value.
class PipelineStateStream final {
  public:
    template <class Value> void add(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE type, const Value& value) {
        static_assert(std::is_trivially_copyable_v<Value> && alignof(Value) <= alignof(void*));
        const std::size_t start = alignUp(bytes.size(), alignof(void*));
        const std::size_t place = alignUp(start + sizeof(type), alignof(Value));
        bytes.resize(place + sizeof(Value));
        std::memcpy(bytes.data() + start, &type, sizeof(type));
        std::memcpy(bytes.data() + place, &value, sizeof(Value));
    }

    // The description of the stream, which points into it and lasts until another part joins it.
    [[nodiscard]] D3D12_PIPELINE_STATE_STREAM_DESC getDescription() noexcept {
        return {.SizeInBytes = bytes.size(), .pPipelineStateSubobjectStream = bytes.data()};
    }

  private:
    [[nodiscard]] static constexpr std::size_t alignUp(std::size_t offset, std::size_t alignment) noexcept {
        return (offset + alignment - 1) / alignment * alignment;
    }

    std::vector<std::byte> bytes;
};

} // namespace haylen::gpu::d3d12
