#include "gpu/BufferRules.hpp"

#include <algorithm>
#include <string>

#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu {

BufferRules::Description BufferRules::check(const Device::BufferDesc& desc, const Device::Capabilities& capabilities) {
    const std::size_t size = desc.data.empty() ? desc.size : desc.data.size();
    const Device::BufferUsage& usage = desc.usage;
    const bool used = usage.vertex || usage.index || usage.uniform || usage.storage || usage.indirect || usage.copySource || usage.copyDestination;
    if (size == 0 || size > capabilities.maxBufferSize || !used) {
        throw ContractError(ContractError::Rule::Buffer);
    }

    if ((usage.storage && !capabilities.hasStorageBuffers() && !capabilities.compute) || (usage.indirect && !capabilities.indirectBuffers)) {
        throw ContractError(ContractError::Rule::Buffer);
    }

    // A stage reads a storage buffer as a whole, in words of 4 bytes and within the largest storage buffer of the device, and the bytes of a stream buffer move every frame, which the descriptors of storage buffers never follow.
    if (usage.storage && (size % 4 != 0 || size > capabilities.maxStorageBufferSize || desc.update == Device::BufferUpdate::Stream)) {
        throw ContractError(ContractError::Rule::Buffer);
    }

    // Direct3D 11 binds a constant buffer as nothing else, so a uniform buffer serves no other draw.
    if (usage.uniform && (usage.vertex || usage.index || usage.storage || usage.indirect)) {
        throw ContractError(ContractError::Rule::Buffer);
    }

    // WebGL2 binds a buffer of indices to no other target than copies, so an index buffer holds no vertices.
    if (usage.index && usage.vertex) {
        throw ContractError(ContractError::Rule::Buffer);
    }

    // An immutable buffer keeps the data it was made with, so it comes with that data and takes no copy into it.
    if (desc.update == Device::BufferUpdate::Immutable && (desc.data.empty() || usage.copyDestination)) {
        throw ContractError(ContractError::Rule::Buffer);
    }

    // Each frame holds its own contents of a stream buffer, which no copy between frames could name.
    if (desc.update == Device::BufferUpdate::Stream && (usage.copySource || usage.copyDestination)) {
        throw ContractError(ContractError::Rule::Buffer);
    }

    return {.size = size, .usage = usage, .update = desc.update, .label = std::string(desc.label)};
}

void BufferRules::checkWrite(const Description& buffer, std::size_t offset, std::size_t size) {
    if (buffer.update == Device::BufferUpdate::Immutable || !isWhole(offset) || offset > buffer.size || size > buffer.size - offset) {
        throw ContractError(ContractError::Rule::BufferWrite);
    }

    if (buffer.update == Device::BufferUpdate::Dynamic && !isWhole(size)) {
        throw ContractError(ContractError::Rule::BufferWrite);
    }
}

void BufferRules::checkCopy(Device::Buffer source, const Description& sourceBuffer, std::size_t sourceOffset, Device::Buffer destination, const Description& destinationBuffer, std::size_t destinationOffset, std::size_t size) {
    if (!sourceBuffer.usage.copySource || !destinationBuffer.usage.copyDestination || source == destination) {
        throw ContractError(ContractError::Rule::BufferWrite);
    }

    if (size == 0 || !isWhole(sourceOffset) || !isWhole(destinationOffset) || !isWhole(size) || !holds(sourceBuffer, sourceOffset, size) || !holds(destinationBuffer, destinationOffset, size)) {
        throw ContractError(ContractError::Rule::BufferWrite);
    }
}

void BufferRules::checkRead(const Description& buffer, std::size_t offset, std::size_t size) {
    if (!buffer.usage.copySource || size == 0 || !isWhole(offset) || !isWhole(size) || !holds(buffer, offset, size)) {
        throw ContractError(ContractError::Rule::Readback);
    }
}

void BufferRules::checkVertex(const Description& buffer) {
    if (!buffer.usage.vertex) {
        throw ContractError(ContractError::Rule::Bindings);
    }
}

void BufferRules::checkIndex(const Description& buffer) {
    if (!buffer.usage.index) {
        throw ContractError(ContractError::Rule::Bindings);
    }
}

void BufferRules::checkUniform(const Description& buffer, std::size_t offset, std::size_t blockSize) {
    if (!buffer.usage.uniform || offset % Device::kUniformBufferAlignment != 0 || !holds(buffer, offset, blockSize)) {
        throw ContractError(ContractError::Rule::Bindings);
    }
}

std::uint32_t BufferRules::getStorageMinimum(const Device::StorageBinding& storage) noexcept {
    return storage.size + storage.stride;
}

void BufferRules::checkStorage(const Description& buffer, std::uint32_t minimum) {
    if (!buffer.usage.storage || buffer.size < minimum) {
        throw ContractError(ContractError::Rule::Bindings);
    }
}

void BufferRules::checkWritableStorage(const Description& buffer, std::uint32_t minimum) {
    checkStorage(buffer, minimum);
    if (buffer.update != Device::BufferUpdate::Dynamic) {
        throw ContractError(ContractError::Rule::Bindings);
    }
}

void BufferRules::checkIndirectDispatch(const Description& buffer, std::size_t offset) {
    if (!buffer.usage.indirect || !isWhole(offset) || !holds(buffer, offset, kDispatchArgumentsSize)) {
        throw ContractError(ContractError::Rule::Dispatch);
    }
}

std::size_t BufferRules::getDrawStride(const Device::IndirectDraws& draws, bool indexed) noexcept {
    if (draws.stride != 0) {
        return draws.stride;
    }

    return indexed ? Device::kIndexedDrawArgumentsSize : Device::kDrawArgumentsSize;
}

void BufferRules::checkIndirectDraw(const Description& buffer, std::size_t offset, std::size_t stride, std::size_t record) {
    if (!buffer.usage.indirect || buffer.update == Device::BufferUpdate::Stream || !isWhole(offset) || !isWhole(stride) || stride < record) {
        throw ContractError(ContractError::Rule::Draw);
    }
}

bool BufferRules::holdsRecords(const Description& buffer, std::size_t offset, int count, std::size_t stride, std::size_t record) noexcept {
    if (count <= 0) {
        return true;
    }

    const std::size_t last = static_cast<std::size_t>(count - 1);
    if (last > (buffer.size / stride)) {
        return false;
    }

    return holds(buffer, offset, (last * stride) + record);
}

bool BufferRules::holds(const Description& buffer, std::size_t offset, std::size_t size) noexcept {
    return size > 0 && offset <= buffer.size && size <= buffer.size - offset;
}

bool BufferRules::isWhole(std::size_t value) noexcept {
    return value % 4 == 0;
}

void BufferRules::StreamWrites::write(std::uint64_t frame, std::size_t offset, std::size_t size) {
    if (boundFrame == frame) {
        throw ContractError(ContractError::Rule::BufferWrite);
    }

    if (writtenFrame != frame) {
        writtenFrame = frame;
        written.clear();
    }

    const auto overlaps = [offset, end = offset + size](const Range& range) { return offset < range.offset + range.size && range.offset < end; };
    if (std::ranges::any_of(written, overlaps)) {
        throw ContractError(ContractError::Rule::BufferWrite);
    }

    written.push_back({.offset = offset, .size = size});
}

void BufferRules::StreamWrites::bind(std::uint64_t frame) noexcept {
    boundFrame = frame;
}

} // namespace haylen::gpu
