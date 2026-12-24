#include "haylen/graphics/ComputePrograms.hpp"

#include <algorithm>
#include <format>
#include <utility>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"

namespace haylen::graphics {

ComputePrograms::ComputePrograms(Device& graphicsDevice, FrameComposer& frameComposer, std::string_view packageName, std::vector<std::string_view> programNames, Loader shaderLoader) : device(graphicsDevice), composer(frameComposer), package(packageName), uniformsLabel(std::format("haylen-{}-uniforms", packageName)), names(std::move(programNames)), loader(std::move(shaderLoader)) {}

ComputePrograms::~ComputePrograms() = default;

std::optional<std::string> ComputePrograms::getRefusal(const gpu::Device::Capabilities& capabilities, const Needs& needs) {
    if (!capabilities.compute) {
        return "the graphics API of this device runs no compute programs";
    }

    if (!capabilities.indirectBuffers) {
        return "the graphics API of this device takes no indirect arguments";
    }

    if (capabilities.maxComputeStorageBuffers < needs.storageBuffers || capabilities.maxWorkgroupInvocations < needs.invocations) {
        return std::format("the compute programs of this device bind fewer than {} storage buffers or run fewer than {} invocations in a workgroup", needs.storageBuffers, needs.invocations);
    }

    return std::nullopt;
}

std::string ComputePrograms::getProgramName(std::string_view name) const {
    std::string made = package + '_';
    for (const char letter : name) {
        if (letter >= 'A' && letter <= 'Z') {
            made += '_';
            made += static_cast<char>(letter - 'A' + 'a');
        } else {
            made += letter;
        }
    }

    return made;
}

void ComputePrograms::load() {
    if (!programs.empty()) {
        return;
    }

    const Shader shader = loader();
    std::vector<ComputeProgram> made;
    made.reserve(names.size());
    for (const std::string_view name : names) {
        made.emplace_back(device, shader, getProgramName(name));
    }

    programs = std::move(made);
}

// Every program is asked, so all of them compile side by side.
bool ComputePrograms::isReady() {
    load();
    bool ready = true;
    for (const ComputeProgram& program : programs) {
        ready = program.isReady(device) && ready;
    }

    return ready && !composer.isHoldingWork();
}

const ComputeProgram& ComputePrograms::get(std::size_t program) {
    load();
    return programs.at(program);
}

// Each binding takes its resource by its name, since the compiler leaves out of a program the bindings that it never reads.
ComputeProgram::Dispatch ComputePrograms::bind(const ComputeProgram& program, std::span<const Named> named) const {
    ComputeProgram::Dispatch made;
    const std::vector<ComputeProgram::Binding>& bindings = program.getBindings(device);
    for (std::size_t slot = 0; slot < bindings.size(); ++slot) {
        const auto found = std::ranges::find(named, std::string_view(bindings[slot].name), &Named::name);
        if (found != named.end()) {
            made.resources[slot] = found->resource;
        }
    }

    return made;
}

void ComputePrograms::dispatch(const ComputeProgram& program, std::initializer_list<Named> named, int groups) {
    dispatch(program, named, std::array{groups, 1, 1});
}

void ComputePrograms::dispatch(const ComputeProgram& program, std::initializer_list<Named> named, const std::array<int, 3>& groups) {
    dispatch(program, std::span(named.begin(), named.size()), groups);
}

void ComputePrograms::dispatch(const ComputeProgram& program, std::span<const Named> named, const std::array<int, 3>& groups) {
    ComputeProgram::Dispatch made = bind(program, named);
    made.groups = groups;
    composer.dispatch(program, made);
}

void ComputePrograms::dispatch(const ComputeProgram& program, std::initializer_list<Named> named, const Buffer& arguments, std::size_t offset) {
    ComputeProgram::Dispatch made = bind(program, std::span(named.begin(), named.size()));
    made.indirect = arguments;
    made.indirectOffset = offset;
    composer.dispatch(program, made);
}

// A frame that outgrows the buffer moves on to a buffer twice as large, while the dispatches that read the old one keep it until the frame ends.
ComputeProgram::Resource ComputePrograms::writeUniforms(std::span<const std::byte> block) {
    if (std::exchange(uniformFrame, getFrame()) != getFrame()) {
        uniformOffset = 0;
    }

    const std::size_t slot = (block.size() + gpu::Device::kUniformBufferAlignment - 1) / gpu::Device::kUniformBufferAlignment * gpu::Device::kUniformBufferAlignment;
    if (!uniforms.isValid() || uniformOffset + slot > uniforms.getSize()) {
        const std::size_t size = std::max({uniforms.isValid() ? uniforms.getSize() * 2 : 0, kUniformSlots * gpu::Device::kUniformBufferAlignment, uniformOffset + slot});
        uniforms = device.createBuffer(size, {.usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = uniformsLabel, .announcesLoss = false});
        uniformOffset = 0;
    }

    device.writeBuffer(uniforms, uniformOffset, block);
    ComputeProgram::Resource placed{.buffer = uniforms, .offset = uniformOffset};
    uniformOffset += slot;
    return placed;
}

// The buffers stay for later frames, so words that change several times in every frame make buffers only in the first of them.
void ComputePrograms::writeWords(Words& words, std::span<const std::uint32_t> values, std::string_view label) {
    const std::span<const std::byte> bytes = std::as_bytes(values);
    const auto isUnread = [this](const Words::Copy& copy) { return copy.readIn != getFrame(); };
    const auto takes = [&](const Words::Copy& copy) { return isUnread(copy) && copy.buffer.getSize() >= bytes.size(); };
    if (words.current >= words.copies.size() || !takes(words.copies[words.current])) {
        auto place = std::ranges::find_if(words.copies, takes);
        if (place == words.copies.end()) {
            // A buffer that outgrew its room grows by more than it needs, so words that grow a little at a time seldom make one.
            const std::size_t largest = words.copies.empty() ? 0 : std::ranges::max(words.copies, {}, [](const Words::Copy& copy) { return copy.buffer.getSize(); }).buffer.getSize();
            const std::size_t grown = largest >= bytes.size() ? largest : std::min(largest * 2, device.getGpu().getCapabilities().maxStorageBufferSize);
            place = std::ranges::find_if(words.copies, isUnread);
            place = place == words.copies.end() ? words.copies.emplace(place) : place;
            place->buffer = device.createBuffer(std::max(bytes.size(), grown), {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = label, .announcesLoss = false});
        }

        words.current = static_cast<std::size_t>(place - words.copies.begin());
    }

    device.writeBuffer(words.copies[words.current].buffer, 0, bytes);
}

ComputeProgram::Resource ComputePrograms::readWords(Words& words) const {
    Words::Copy& copy = words.copies.at(words.current);
    copy.readIn = getFrame();
    return {.buffer = copy.buffer};
}

std::uint64_t ComputePrograms::getFrame() const noexcept {
    return composer.getSubmission();
}

} // namespace haylen::graphics
