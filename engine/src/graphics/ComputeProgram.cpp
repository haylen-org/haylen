#include "haylen/graphics/ComputeProgram.hpp"

#include <algorithm>
#include <exception>
#include <format>
#include <memory>
#include <stdexcept>
#include <utility>

#include "gpu/ImageInfo.hpp"
#include "graphics/ShaderResource.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics {

// What the handles of one compute program share: the shader and the name of the program, the key of its pipeline among those of the shader, its bindings with the version of the shader they were read from, and why the program did not compile, for the version of the shader that failed.
struct ComputeProgram::State {
    Shader shader;
    std::string name;
    std::uint64_t pipelineKey = 0;
    std::vector<Binding> bindings;
    std::optional<std::uint32_t> version;
    std::exception_ptr failure;
    std::uint32_t failedVersion = 0;
};

ComputeProgram::ComputeProgram(Device& device, Shader shader, std::string_view program) : state(std::make_shared<State>()) {
    core::Fnv1a<std::uint64_t> key;
    key.mix("compute/");
    key.mix(program);
    state->shader = std::move(shader);
    state->name = std::string(program);
    state->pipelineKey = key.getValue();
    read(device);
}

const Shader& ComputeProgram::getShader() const noexcept {
    return state->shader;
}

const std::string& ComputeProgram::getName() const noexcept {
    return state->name;
}

const std::vector<ComputeProgram::Binding>& ComputeProgram::getBindings(Device& device) const {
    read(device);
    return state->bindings;
}

std::optional<std::size_t> ComputeProgram::findBinding(Device& device, std::string_view binding) const {
    read(device);
    const auto found = std::ranges::find(state->bindings, binding, &Binding::name);
    if (found == state->bindings.end()) {
        return std::nullopt;
    }

    return static_cast<std::size_t>(found - state->bindings.begin());
}

std::array<int, 3> ComputeProgram::getWorkgroupSize(Device& device) const {
    return state->shader.getResource()->getLayout(state->name, device.getGpu()).workgroupSize;
}

// The reflection of a compute program lists its uniform blocks, storage buffers, storage images and textures, and each texture takes the type of the sampler that samples it.
void ComputeProgram::read(Device& device) const {
    const std::uint32_t current = state->shader.getVersion();
    if (state->version == current) {
        return;
    }

    const ShaderResource& shader = *state->shader.getResource();
    if (!shader.getInfo(state->name).compute) {
        throw std::invalid_argument(std::format("The shader program \"{}/{}\" is a render program, which runs no dispatch. Name a compute program of the shader.", state->shader.getName(), state->name));
    }

    shader.checkProgram(device.getGpu(), state->name);
    const ShaderResource::LayoutInfo& layout = shader.getLayout(state->name, device.getGpu());
    state->bindings.clear();
    for (const ShaderResource::Block& block : layout.blocks) {
        state->bindings.push_back({.name = std::string(block.name), .kind = Kind::UniformBuffer, .slot = block.slot, .size = block.size});
    }

    for (const ShaderResource::StorageInfo& storage : layout.storageBuffers) {
        state->bindings.push_back({.name = std::string(storage.name), .kind = Kind::StorageBuffer, .slot = storage.slot, .size = storage.size, .stride = storage.stride, .writable = storage.writable});
    }

    for (const ShaderResource::ImageInfo& image : layout.images) {
        state->bindings.push_back({.name = std::string(image.name), .kind = Kind::StorageImage, .slot = image.slot, .writable = true, .readable = image.readable, .type = image.type, .format = image.format});
    }

    for (const ShaderResource::TextureInfo& texture : layout.textures) {
        Binding binding{.name = std::string(texture.name), .kind = Kind::Texture, .slot = texture.slot, .type = texture.type, .sampleType = texture.sampleType, .multisampled = texture.multisampled};
        for (const ShaderResource::Pair& pair : layout.pairs) {
            if (pair.texture != texture.slot) {
                continue;
            }

            const auto sampler = std::ranges::find(layout.samplers, pair.sampler, &ShaderResource::SamplerInfo::slot);
            if (sampler != layout.samplers.end()) {
                binding.samplerType = sampler->type;
            }
        }

        state->bindings.push_back(std::move(binding));
    }

    state->version = current;
}

void ComputeProgram::check(Device& device, const Dispatch& dispatch) const {
    read(device);
    for (std::size_t index = 0; index < state->bindings.size(); ++index) {
        const Binding& binding = state->bindings[index];
        const Resource& resource = dispatch.resources[index];
        switch (binding.kind) {
        case Kind::UniformBuffer:
        case Kind::StorageBuffer:
            checkBuffer(binding, resource);
            break;
        case Kind::StorageImage:
            checkStorageImage(binding, resource);
            break;
        case Kind::Texture:
            checkTexture(device, binding, resource, dispatch);
            break;
        }

        if (binding.writable) {
            checkWrittenOnce(index, dispatch);
        }
    }

    checkGroups(device, dispatch);
}

void ComputeProgram::checkBuffer(const Binding& binding, const Resource& resource) const {
    const Buffer& buffer = resource.buffer;
    if (binding.kind == Kind::UniformBuffer) {
        const bool fits = buffer.isValid() && buffer.getUsage().uniform && resource.offset % gpu::Device::kUniformBufferAlignment == 0 && resource.offset <= buffer.getSize() && binding.size <= buffer.getSize() - resource.offset;
        if (!fits) {
            throw std::invalid_argument(std::format("{} takes a buffer of the usage \"uniform\" with room for its {} bytes from an offset that is a multiple of {} bytes.", describe(binding), binding.size, gpu::Device::kUniformBufferAlignment));
        }

        return;
    }

    const std::size_t minimum = static_cast<std::size_t>(binding.size) + binding.stride;
    if (!buffer.isValid() || !buffer.getUsage().storage || buffer.getSize() < minimum) {
        throw std::invalid_argument(std::format("{} takes a buffer of the usage \"storage\" of at least {} bytes.", describe(binding), minimum));
    }

    if (binding.writable && buffer.getUpdate() != Buffer::Update::Dynamic) {
        throw std::invalid_argument(std::format("{} writes its buffer, so the buffer is \"dynamic\".", describe(binding)));
    }
}

void ComputeProgram::checkStorageImage(const Binding& binding, const Resource& resource) const {
    const Texture& texture = resource.texture;
    if (!texture.isValid() || !texture.isStorage() || texture.isView()) {
        throw std::invalid_argument(std::format("{} takes a storage texture, which \"graphics.newStorageTexture\" makes, and never a view of one.", describe(binding)));
    }

    const std::string_view type = Texture::typeName(binding.type);
    const std::string_view format = binding.format ? core::EnumNames<gpu::Device::PixelFormat>::name(*binding.format) : std::string_view();
    if (texture.getType() != binding.type || texture.getFormat() != binding.format) {
        throw std::invalid_argument(std::format("{} takes a storage texture of the kind \"{}\" and the format \"{}\".", describe(binding), type, format));
    }

    if (resource.mipLevel < 0 || resource.mipLevel >= texture.getMipLevels()) {
        throw std::invalid_argument(std::format("{} takes a mip level of its storage texture from 0 to {}, not {}.", describe(binding), texture.getMipLevels() - 1, resource.mipLevel));
    }
}

// A texture reads every layer of its mip levels, so it reaches a storage image that writes one of them in the image it shows.
void ComputeProgram::checkTexture(Device& device, const Binding& binding, const Resource& resource, const Dispatch& dispatch) const {
    const Texture& texture = resource.texture;
    if (!texture.isValid() || texture.getType() != binding.type) {
        throw std::invalid_argument(std::format("{} takes a texture of the kind \"{}\".", describe(binding), Texture::typeName(binding.type)));
    }

    if (binding.multisampled || binding.samplerType == gpu::Device::SamplerType::Comparison) {
        throw std::invalid_argument(std::format("{} reads the samples of a multisampled image or compares depths, which only the renderers of the engine bind. Sample the texture as a plain texture.", describe(binding)));
    }

    const gpu::Device::PixelFormat format = texture.getFormat();
    const bool depth = gpu::ImageInfo::isDepth(format);
    if ((binding.sampleType == gpu::Device::SampleType::Depth) != depth) {
        throw std::invalid_argument(std::format("{} takes a {} texture, not one of the format \"{}\".", describe(binding), binding.sampleType == gpu::Device::SampleType::Depth ? "depth" : "color", core::EnumNames<gpu::Device::PixelFormat>::name(format)));
    }

    const bool filters = device.getGpu().getCapabilities().getFormat(format).filter;
    if (binding.sampleType == gpu::Device::SampleType::Float && !filters) {
        throw std::invalid_argument(std::format("{} filters, and this device samples the format \"{}\" only without filtering.", describe(binding), core::EnumNames<gpu::Device::PixelFormat>::name(format)));
    }

    if (binding.samplerType == gpu::Device::SamplerType::NonFiltering && texture.getOptions().filters()) {
        throw std::invalid_argument(std::format("{} samples without filtering, so its texture takes the filter \"nearest\".", describe(binding)));
    }

    const TextureResource& sampled = *texture.getResource();
    const TextureResource& image = sampled.getViewed();
    const int firstLevel = sampled.getBaseMipLevel();
    for (std::size_t index = 0; index < state->bindings.size(); ++index) {
        const Resource& stored = dispatch.resources[index];
        if (state->bindings[index].kind != Kind::StorageImage || !stored.texture.isValid() || stored.texture.getResource().get() != &image) {
            continue;
        }

        if (stored.mipLevel >= firstLevel && stored.mipLevel < firstLevel + sampled.getMipLevels()) {
            throw std::invalid_argument(std::format("{} samples the mip level {} that the binding \"{}\" writes. Sample a view of the other mip levels of the storage texture.", describe(binding), stored.mipLevel, state->bindings[index].name));
        }
    }
}

void ComputeProgram::checkWrittenOnce(std::size_t index, const Dispatch& dispatch) const {
    const Binding& written = state->bindings[index];
    const Resource& resource = dispatch.resources[index];
    for (std::size_t other = 0; other < state->bindings.size(); ++other) {
        const Binding& binding = state->bindings[other];
        const Resource& bound = dispatch.resources[other];
        bool shared = false;
        if (written.kind == Kind::StorageBuffer) {
            shared = binding.kind != Kind::StorageImage && binding.kind != Kind::Texture && bound.buffer == resource.buffer;
        } else {
            shared = binding.kind == Kind::StorageImage && bound.texture == resource.texture && bound.mipLevel == resource.mipLevel;
        }

        if (other != index && shared) {
            throw std::invalid_argument(std::format("{} writes what the binding \"{}\" binds too. Bind what a dispatch writes once.", describe(written), binding.name));
        }
    }

    if (written.kind == Kind::StorageBuffer && dispatch.indirect.isValid() && dispatch.indirect == resource.buffer) {
        throw std::invalid_argument(std::format("{} writes the buffer that the dispatch reads its workgroups from. Write the workgroups in a dispatch before it.", describe(written)));
    }
}

void ComputeProgram::checkGroups(Device& device, const Dispatch& dispatch) const {
    if (dispatch.indirect.isValid()) {
        const Buffer& buffer = dispatch.indirect;
        const bool fits = buffer.getUsage().indirect && dispatch.indirectOffset % 4 == 0 && dispatch.indirectOffset <= buffer.getSize() && buffer.getSize() - dispatch.indirectOffset >= 12;
        if (!fits) {
            throw std::invalid_argument(std::format("The indirect dispatch of the compute program \"{}/{}\" reads its three counts of workgroups from a buffer of the usage \"indirect\", at an offset that is a multiple of 4 bytes with 12 bytes from there.", state->shader.getName(), state->name));
        }

        return;
    }

    const int most = device.getGpu().getCapabilities().maxWorkgroupCount;
    for (const int groups : dispatch.groups) {
        if (groups < 0 || groups > most) {
            throw std::invalid_argument(std::format("A dispatch of the compute program \"{}/{}\" runs from 0 to {} workgroups along each axis, not {}.", state->shader.getName(), state->name, most, groups));
        }
    }
}

std::string ComputeProgram::describe(const Binding& binding) const {
    return std::format("The binding \"{}\" of the compute program \"{}/{}\"", binding.name, state->shader.getName(), state->name);
}

gpu::Device::Pipeline ComputeProgram::getPipeline(Device& device) const {
    throwFailure();
    const gpu::Device::Pipeline kept = state->shader.findPipeline(state->pipelineKey);
    if (kept.isValid() && device.getGpu().getPipelineState(kept) == gpu::Device::PipelineState::Ready) {
        return kept;
    }

    return compile(device, nullptr);
}

bool ComputeProgram::isReady(Device& device) const {
    if (advance(device)) {
        return true;
    }

    device.followCompile(*this);
    return false;
}

// A pipeline that failed in the background compiles once more at once, since only that call says why it failed.
bool ComputeProgram::advance(Device& device) const {
    read(device);
    throwFailure();

    const gpu::Device::Pipeline kept = state->shader.findPipeline(state->pipelineKey);
    if (!kept.isValid() && !state->shader.isProgramReady(device, state->name)) {
        return false;
    }

    const gpu::Device::Pipeline pipeline = kept.isValid() ? kept : compile(device, &device.getPipelineQueue());
    const gpu::Device::PipelineState progress = device.getGpu().getPipelineState(pipeline);
    if (progress == gpu::Device::PipelineState::Failed) {
        compile(device, nullptr);
    }

    return progress != gpu::Device::PipelineState::Compiling;
}

gpu::Device::Pipeline ComputeProgram::compile(Device& device, core::SerialQueue* queue) const {
    try {
        const Shader::Program& made = state->shader.getProgram(device, state->name);
        const std::string label = std::format("{}/{}", state->shader.getName(), state->name);
        return state->shader.keepPipeline(state->pipelineKey, device.makeComputePipeline({.program = made.program.get(), .compileQueue = queue, .label = label}));
    } catch (...) {
        state->failure = std::current_exception();
        state->failedVersion = state->shader.getVersion();
        throw;
    }
}

void ComputeProgram::throwFailure() const {
    if (state->failure && state->failedVersion == state->shader.getVersion()) {
        std::rethrow_exception(state->failure);
    }
}

// Each sampler of the program takes the sampler of the texture it samples, and one that the program declares and samples nothing with takes a plain one.
gpu::Device::ComputeBindings ComputeProgram::bind(Device& device, const Dispatch& dispatch) const {
    read(device);
    gpu::Device::ComputeBindings bound;
    for (std::size_t index = 0; index < state->bindings.size(); ++index) {
        const Binding& binding = state->bindings[index];
        const Resource& resource = dispatch.resources[index];
        const auto slot = static_cast<std::size_t>(binding.slot);
        switch (binding.kind) {
        case Kind::UniformBuffer:
            bound.uniformBuffers[slot] = {.buffer = resource.buffer.getGpuBuffer(), .offset = resource.offset};
            break;
        case Kind::StorageBuffer:
            bound.storageBuffers[slot] = resource.buffer.getGpuBuffer();
            break;
        case Kind::StorageImage:
            device.noteWritten(resource.texture);
            bound.storageImages[slot] = {.image = resource.texture.getResource()->getImage(), .mipLevel = resource.mipLevel};
            break;
        case Kind::Texture:
            device.requestLevels(resource.texture);
            bound.textures[slot] = resource.texture.getResource()->getImage();
            break;
        }
    }

    for (const auto& [sampler, texture] : state->shader.getProgram(device, state->name).samplers) {
        const auto found = std::ranges::find_if(state->bindings, [texture](const Binding& binding) { return binding.kind == Kind::Texture && binding.slot == texture; });
        gpu::Device::Sampler& taken = bound.samplers[static_cast<std::size_t>(sampler)];
        if (found == state->bindings.end()) {
            taken = device.getSampler({.filter = Texture::Filter::Nearest});
            continue;
        }

        const Resource& resource = dispatch.resources[static_cast<std::size_t>(found - state->bindings.begin())];
        taken = resource.texture.getResource()->getSampler();
    }

    return bound;
}

} // namespace haylen::graphics
