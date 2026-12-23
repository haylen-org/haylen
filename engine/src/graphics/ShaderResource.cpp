#include "graphics/ShaderResource.hpp"

#include <algorithm>
#include <array>
#include <bitset>
#include <cstdint>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "graphics/ShaderPackageUniformTypes.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/graphics/ShaderPackageError.hpp"
#include "haylen/port/Contract.hpp"

namespace haylen::graphics {

const ShaderResource::Attribute* ShaderResource::LayoutInfo::findAttribute(std::string_view attribute) const noexcept {
    const auto found = std::ranges::find(attributes, attribute, &Attribute::name);
    return found == attributes.end() ? nullptr : &*found;
}

gpu::Language ShaderResource::getLanguage(std::uint8_t target) noexcept {
    static_assert(core::EnumNames<gpu::Language>::kNames.size() == ShaderPackage::kTargetCount + 1, "Every target of a package is one shader language after the first.");
    return static_cast<gpu::Language>(target + 1U);
}

bool ShaderResource::isBinary(gpu::Language language) noexcept {
    return language == gpu::Language::Spirv || language == gpu::Language::Dxil || language == gpu::Language::Port;
}

gpu::Device::Stage ShaderResource::readStage(std::uint8_t value) {
    switch (value) {
    case ShaderPackage::kVertexStage:
        return gpu::Device::Stage::Vertex;
    case ShaderPackage::kFragmentStage:
        return gpu::Device::Stage::Fragment;
    case ShaderPackage::kComputeStage:
        return gpu::Device::Stage::Compute;
    default:
        throw ShaderPackageError(ShaderPackageError::Problem::Stage);
    }
}

// A uniform block of a render program is read by its vertex stage, its fragment stage or both, and one of a compute program by its compute stage alone.
gpu::Device::Stages ShaderResource::readStages(std::uint8_t bits) {
    if (bits == ShaderPackage::kComputeStageBit) {
        return {.compute = true};
    }

    const std::uint8_t render = ShaderPackage::kVertexStageBit | ShaderPackage::kFragmentStageBit;
    if (bits == 0 || (bits & ~render) != 0) {
        throw ShaderPackageError(ShaderPackageError::Problem::Stage);
    }

    return {.vertex = (bits & ShaderPackage::kVertexStageBit) != 0, .fragment = (bits & ShaderPackage::kFragmentStageBit) != 0};
}

int ShaderResource::readSlot(int value, std::size_t limit) {
    if (value < 0 || static_cast<std::size_t>(value) >= limit) {
        throw ShaderPackageError(ShaderPackageError::Problem::SlotRange);
    }

    return value;
}

std::uint32_t ShaderResource::readBlockSize(std::uint32_t value) {
    if (value == 0 || value % 16 != 0) {
        throw ShaderPackageError(ShaderPackageError::Problem::BlockSize);
    }

    return value;
}

// The format numbers the types of textures `2d`, `2d_array`, `3d`, `cube`, `cube_array` and `2d_multisample`, of which the last reads a flat image with samples.
gpu::Device::TextureType ShaderResource::readTextureType(std::uint8_t value) {
    static constexpr std::array<gpu::Device::TextureType, 6> kTypes{gpu::Device::TextureType::Flat, gpu::Device::TextureType::Array, gpu::Device::TextureType::Volume, gpu::Device::TextureType::Cube, gpu::Device::TextureType::CubeArray, gpu::Device::TextureType::Flat};
    if (value >= kTypes.size()) {
        throw ShaderPackageError(ShaderPackageError::Problem::TextureType);
    }

    return kTypes[value];
}

// A storage image is of the types `2d`, `2d_array` or `3d`, which the format numbers as it numbers the types of textures.
gpu::Device::TextureType ShaderResource::readImageType(std::uint8_t value) {
    static constexpr std::array<gpu::Device::TextureType, 3> kTypes{gpu::Device::TextureType::Flat, gpu::Device::TextureType::Array, gpu::Device::TextureType::Volume};
    if (value >= kTypes.size()) {
        throw ShaderPackageError(ShaderPackageError::Problem::TextureType);
    }

    return kTypes[value];
}

// The format numbers the formats of storage images `rgba32f`, `rgba16f`, `r32f` and `rgba8`, which every GPU device with compute writes, before the formats of signed normalized values and of integers, which no pixel format of Haylen holds.
std::optional<gpu::Device::PixelFormat> ShaderResource::readImageFormat(std::uint8_t value) noexcept {
    static constexpr std::array<gpu::Device::PixelFormat, 4> kFormats{gpu::Device::PixelFormat::Rgba32Float, gpu::Device::PixelFormat::Rgba16Float, gpu::Device::PixelFormat::R32Float, gpu::Device::PixelFormat::Rgba8};
    if (value >= kFormats.size()) {
        return std::nullopt;
    }

    return kFormats[value];
}

gpu::Device::SampleType ShaderResource::readSampleType(std::uint8_t value) {
    static constexpr std::array<gpu::Device::SampleType, 5> kTypes{gpu::Device::SampleType::Float, gpu::Device::SampleType::UnfilterableFloat, gpu::Device::SampleType::Depth, gpu::Device::SampleType::SignedInteger, gpu::Device::SampleType::UnsignedInteger};
    if (value >= kTypes.size()) {
        throw ShaderPackageError(ShaderPackageError::Problem::SampleType);
    }

    return kTypes[value];
}

gpu::Device::SamplerType ShaderResource::readSamplerType(std::uint8_t value) {
    static constexpr std::array<gpu::Device::SamplerType, 3> kTypes{gpu::Device::SamplerType::Filtering, gpu::Device::SamplerType::NonFiltering, gpu::Device::SamplerType::Comparison};
    if (value >= kTypes.size()) {
        throw ShaderPackageError(ShaderPackageError::Problem::SamplerType);
    }

    return kTypes[value];
}

// Every slot the program declares needs a binding in every language. SPIR-V and the language of a port name the descriptor set and the binding of each slot, WGSL places the uniform blocks in the bind group 0 and the textures and samplers in 1, and the other languages have no sets.
ShaderResource::Binding ShaderResource::readBinding(const std::vector<ShaderPackage::Binding>& entries, int slot, gpu::Language language) {
    const auto found = std::ranges::find(entries, slot, &ShaderPackage::Binding::slot);
    if (found == entries.end()) {
        throw ShaderPackageError(ShaderPackageError::Problem::MissingBinding);
    }

    const int set = isBinary(language) || language == gpu::Language::Wgsl ? found->set : 0;
    return {.slot = slot, .binding = found->binding, .set = set};
}

ShaderResource::LayoutInfo ShaderResource::readLayout(const ShaderPackage::Layout& layout) {
    LayoutInfo info;
    info.attributes.reserve(layout.attributes.size());
    for (const ShaderPackage::Attribute& attribute : layout.attributes) {
        info.attributes.push_back({.location = readSlot(attribute.location, gpu::Device::kMaxAttributes), .name = attribute.name});
    }

    info.blocks.reserve(layout.blocks.size());
    std::bitset<gpu::Device::kMaxBlocks> blockSlots;
    for (const ShaderPackage::Block& block : layout.blocks) {
        Block read{.name = block.name, .stages = readStages(block.stages), .slot = readSlot(block.slot, gpu::Device::kMaxBlocks), .size = readBlockSize(block.size)};
        if (blockSlots.test(static_cast<std::size_t>(read.slot))) {
            throw ShaderPackageError(ShaderPackageError::Problem::SharedSlot);
        }

        blockSlots.set(static_cast<std::size_t>(read.slot));
        info.render = info.render || read.stages.vertex || read.stages.fragment;
        info.compute = info.compute || read.stages.compute;
        info.blocks.push_back(std::move(read));
    }

    // A storage buffer holds bytes before its array without a size or an array of whole words, as the compiler lays it out by the std430 rules.
    info.storageBuffers.reserve(layout.storageBuffers.size());
    std::bitset<gpu::Device::kMaxStorageBuffers> storageSlots;
    for (const ShaderPackage::StorageBuffer& buffer : layout.storageBuffers) {
        StorageInfo read{.name = buffer.name, .stage = readStage(buffer.stage), .slot = readSlot(buffer.slot, gpu::Device::kMaxStorageBuffers), .size = buffer.size, .stride = buffer.stride, .writable = buffer.access != 0};
        if ((read.size == 0 && read.stride == 0) || read.size % 4 != 0 || read.stride % 4 != 0) {
            throw ShaderPackageError(ShaderPackageError::Problem::BlockSize);
        }

        if (storageSlots.test(static_cast<std::size_t>(read.slot))) {
            throw ShaderPackageError(ShaderPackageError::Problem::SharedSlot);
        }

        storageSlots.set(static_cast<std::size_t>(read.slot));
        info.addStage(read.stage);
        info.storageBuffers.push_back(std::move(read));
    }

    // A storage image belongs to the compute stage, which writes it and reads it too when the source declares it `read_write`.
    info.images.reserve(layout.images.size());
    std::bitset<gpu::Device::kMaxStorageImages> imageSlots;
    for (const ShaderPackage::Image& image : layout.images) {
        ImageInfo read{.name = image.name, .slot = readSlot(image.slot, gpu::Device::kMaxStorageImages), .type = readImageType(image.type), .format = readImageFormat(image.format), .readable = image.access == 2};
        if (readStage(image.stage) != gpu::Device::Stage::Compute) {
            throw ShaderPackageError(ShaderPackageError::Problem::Stage);
        }

        if (imageSlots.test(static_cast<std::size_t>(read.slot))) {
            throw ShaderPackageError(ShaderPackageError::Problem::SharedSlot);
        }

        imageSlots.set(static_cast<std::size_t>(read.slot));
        info.addStage(gpu::Device::Stage::Compute);
        info.images.push_back(read);
    }

    info.textures.reserve(layout.textures.size());
    std::bitset<gpu::Device::kMaxTextures> textureSlots;
    for (const ShaderPackage::Texture& texture : layout.textures) {
        TextureInfo read{.name = texture.name, .stage = readStage(texture.stage), .slot = readSlot(texture.slot, gpu::Device::kMaxTextures), .type = readTextureType(texture.type), .sampleType = readSampleType(texture.sampleType), .multisampled = texture.type == 5};
        if (textureSlots.test(static_cast<std::size_t>(read.slot))) {
            throw ShaderPackageError(ShaderPackageError::Problem::SharedSlot);
        }

        textureSlots.set(static_cast<std::size_t>(read.slot));
        info.addStage(read.stage);
        info.textures.push_back(std::move(read));
    }

    info.samplers.reserve(layout.samplers.size());
    std::bitset<gpu::Device::kMaxSamplers> samplerSlots;
    for (const ShaderPackage::Sampler& sampler : layout.samplers) {
        SamplerInfo read{.name = sampler.name, .stage = readStage(sampler.stage), .slot = readSlot(sampler.slot, gpu::Device::kMaxSamplers), .type = readSamplerType(sampler.type)};
        if (samplerSlots.test(static_cast<std::size_t>(read.slot))) {
            throw ShaderPackageError(ShaderPackageError::Problem::SharedSlot);
        }

        samplerSlots.set(static_cast<std::size_t>(read.slot));
        info.addStage(read.stage);
        info.samplers.push_back(std::move(read));
    }

    info.pairs.reserve(layout.pairs.size());
    for (const ShaderPackage::Pair& pair : layout.pairs) {
        Pair read{.stage = readStage(pair.stage), .texture = readSlot(pair.texture, gpu::Device::kMaxTextures), .sampler = readSlot(pair.sampler, gpu::Device::kMaxSamplers), .name = pair.name};
        if (!textureSlots.test(static_cast<std::size_t>(read.texture)) || !samplerSlots.test(static_cast<std::size_t>(read.sampler))) {
            throw ShaderPackageError(ShaderPackageError::Problem::UnknownPair);
        }

        info.addStage(read.stage);
        info.pairs.push_back(std::move(read));
    }

    // The package checked that every stream frame names textures and a block of its reflection.
    info.frames.reserve(layout.frames.size());
    for (const ShaderPackage::Frame& frame : layout.frames) {
        gpu::Device::FrameBinding read{.stage = readStage(frame.stage), .texture = readSlot(frame.texture, gpu::Device::kMaxTextures)};
        if (frame.planes) {
            read.planes = gpu::Device::FrameBinding::Planes{.chroma = readSlot(frame.planes->chroma, gpu::Device::kMaxTextures), .conversion = readSlot(frame.planes->conversion, gpu::Device::kMaxBlocks)};
            info.chromaTextures |= 1U << static_cast<unsigned>(read.planes->chroma);
            info.conversionBlocks |= 1U << static_cast<unsigned>(read.planes->conversion);
        }

        info.addStage(read.stage);
        info.frames.push_back(read);
    }

    // A program without color outputs draws depth alone, such as into a shadow map.
    if (std::cmp_greater(layout.outputs, gpu::Device::kMaxColorTargets)) {
        throw ShaderPackageError(ShaderPackageError::Problem::Outputs);
    }

    info.outputs = layout.outputs;
    for (std::size_t axis = 0; axis < info.workgroupSize.size(); ++axis) {
        info.workgroupSize[axis] = layout.workgroupSize[axis];
    }

    return info;
}

// Every slot of the reflection needs a binding in every language, and the GLSL targets name every uniform block. A language without storage buffers has a reflection without them.
ShaderResource::InterfaceInfo ShaderResource::readInterface(const ShaderPackage::Interface& described, const LayoutInfo& layout, gpu::Language language) {
    InterfaceInfo read{.vertexEntry = described.vertex.entry, .vertexProfile = described.vertex.profile, .fragmentEntry = described.fragment.entry, .fragmentProfile = described.fragment.profile, .computeEntry = described.compute.entry, .computeProfile = described.compute.profile};
    if (!layout.storageBuffers.empty() && !gpu::Device::readsStorageBuffers(language)) {
        throw ShaderPackageError(ShaderPackageError::Problem::MissingBinding);
    }

    read.storageBindings.reserve(layout.storageBuffers.size());
    for (const StorageInfo& buffer : layout.storageBuffers) {
        read.storageBindings.push_back(readBinding(described.storageBuffers, buffer.slot, language));
    }

    read.imageBindings.reserve(layout.images.size());
    for (const ImageInfo& image : layout.images) {
        read.imageBindings.push_back(readBinding(described.images, image.slot, language));
    }

    const bool glsl = language == gpu::Language::Glsl430 || language == gpu::Language::Glsl300es || language == gpu::Language::Glsl310es;
    if (glsl) {
        if (described.blockNames.size() != layout.blocks.size()) {
            throw ShaderPackageError(ShaderPackageError::Problem::OpenGlBlock);
        }

        read.glslBlocks.reserve(layout.blocks.size());
        for (const Block& block : layout.blocks) {
            const auto found = std::ranges::find(described.blockNames, block.slot, &std::pair<int, std::string_view>::first);
            if (found == described.blockNames.end() || found->second.empty()) {
                throw ShaderPackageError(ShaderPackageError::Problem::OpenGlBlock);
            }

            read.glslBlocks.push_back({.slot = block.slot, .name = found->second});
        }

        return read;
    }

    read.blockBindings.reserve(layout.blocks.size());
    for (const Block& block : layout.blocks) {
        read.blockBindings.push_back(readBinding(described.blocks, block.slot, language));
    }

    read.textureBindings.reserve(layout.textures.size());
    for (const TextureInfo& texture : layout.textures) {
        read.textureBindings.push_back(readBinding(described.textures, texture.slot, language));
    }

    read.samplerBindings.reserve(layout.samplers.size());
    for (const SamplerInfo& sampler : layout.samplers) {
        read.samplerBindings.push_back(readBinding(described.samplers, sampler.slot, language));
    }

    return read;
}

// A program takes, for each language, the shared reflection of its code and the interface that the reflection and its interface give, which the programs that share both share. Renderers draw with its render programs and dispatches run its compute programs, so the stages of a reflection are those of the kind of its programs.
ShaderResource::ProgramInfo ShaderResource::readProgram(const ShaderPackage& read, const ShaderPackage::Program& program, std::map<std::tuple<std::size_t, std::size_t, std::uint8_t>, std::size_t>& places) {
    ProgramInfo info{.program = program.program, .key = program.key, .requirements = program.requirements, .compute = program.kind == ShaderPackage::kComputeKind};
    for (const ShaderPackage::Code& code : program.codes) {
        const LayoutInfo& layout = layouts[code.layout];
        if (info.compute ? layout.render : layout.compute) {
            throw ShaderPackageError(ShaderPackageError::Problem::Stage);
        }

        const gpu::Language language = getLanguage(code.target);
        const auto [found, added] = places.try_emplace(std::make_tuple(code.layout, code.interfaceIndex, code.target), interfaces.size());
        if (added) {
            interfaces.push_back(readInterface(read.getInterfaces()[code.interfaceIndex], layout, language));
        }

        info.targets[static_cast<std::size_t>(language)] = Target{.vertex = code.vertex, .fragment = code.fragment, .compute = code.compute, .layout = code.layout, .interfaceIndex = found->second};
    }

    return info;
}

std::optional<ShaderResource::Target> ShaderResource::findTarget(const ProgramInfo& program, const gpu::Device& device) const noexcept {
    const gpu::Language language = device.getLanguage();
    if (language != gpu::Language::None) {
        return program.targets[static_cast<std::size_t>(language)];
    }

    // The device of the headless platform draws no code, and its programs take the reflection that a device with its capabilities would read.
    const bool storage = device.getCapabilities().hasStorageBuffers();
    for (std::size_t index = 0; index < program.targets.size(); ++index) {
        if (program.targets[index] && gpu::Device::readsStorageBuffers(static_cast<gpu::Language>(index)) == storage) {
            return program.targets[index];
        }
    }

    return std::nullopt;
}

ShaderResource::Target ShaderResource::getTarget(std::string_view program, const gpu::Device& device) const {
    const std::optional<Target> target = findTarget(getInfo(program), device);
    if (!target) {
        throw std::invalid_argument(std::format("The shader program \"{}/{}\" has no code for the graphics API that this device draws with. Run the app with \"haylen app run\", which compiles its shaders again.", name, program));
    }

    return *target;
}

const ShaderResource::LayoutInfo& ShaderResource::getLayout(std::string_view program, const gpu::Device& device) const {
    return layouts[getTarget(program, device).layout];
}

const std::vector<ShaderResource::LibraryBinding>& ShaderResource::getLibrary(std::string_view program, const gpu::Device& device) const {
    return layoutLibraries[getTarget(program, device).layout];
}

bool ShaderResource::isEngineBlock(std::string_view block) noexcept {
    return block.starts_with(kEnginePrefix);
}

bool ShaderResource::isEngineTexture(std::string_view texture) noexcept {
    return texture.starts_with(kEnginePrefix) || std::ranges::find(kEngineTextures, texture) != kEngineTextures.end();
}

// The material blocks are the blocks of either stage that the shader library does not own, such as the values of a surface shader of 3D that move its vertices. The members of the material blocks come from the program that declares each block first. The count and the offset of a member never go past the bytes of its block, so the bytes of a uniform never wrap around.
void ShaderResource::readMaterialBlocks(const ShaderPackage::Layout& layout) {
    for (const ShaderPackage::Block& block : layout.blocks) {
        if (isEngineBlock(block.name) || std::ranges::find(blocks, block.name, &Shader::Block::name) != blocks.end()) {
            continue;
        }

        blocks.push_back({.name = std::string(block.name), .slot = readSlot(block.slot, gpu::Device::kMaxBlocks), .size = readBlockSize(block.size)});
        for (const ShaderPackage::Member& member : block.members) {
            const std::optional<Shader::UniformType> type = ShaderPackageUniformTypes::fromName(member.type);
            if (!type) {
                throw ShaderPackageError(ShaderPackageError::Problem::UniformType);
            }

            const std::uint32_t size = blocks.back().size;
            const std::uint64_t element = static_cast<std::uint64_t>(Shader::getComponentCount(*type)) * 4U;
            const bool bounded = member.count >= 1 && member.count <= size && member.offset <= size;
            if (!bounded || std::uint64_t{member.offset} + (std::uint64_t{member.count} - 1U) * Shader::getArrayStride(*type) + element > size) {
                throw ShaderPackageError(ShaderPackageError::Problem::UniformLayout);
            }

            uniforms.push_back({.name = std::string(member.name), .type = *type, .count = static_cast<int>(member.count), .offset = member.offset, .block = blocks.size() - 1});
        }
    }
}

// The uniforms that a program reads are the members of its blocks, of the library and of the shader alike, that its compiler marked as read in either stage.
void ShaderResource::readUsedUniforms(const ShaderPackage::Layout& layout, std::vector<std::string_view>& read) {
    for (const ShaderPackage::Block& block : layout.blocks) {
        for (const ShaderPackage::Member& member : block.members) {
            if (member.read) {
                read.push_back(member.name);
            }
        }
    }
}

// Materials fill the blocks that the shader library does not own, which every program of the package reads with the same slot and size, and bind the textures it does not own, while the storage buffers that the shader library does not own are for the renderer that draws the shader to bind.
void ShaderResource::readMaterialBindings(const LayoutInfo& layout) {
    for (const StorageInfo& buffer : layout.storageBuffers) {
        if (!isEngineBlock(buffer.name) && std::ranges::find(storageBuffers, buffer.name) == storageBuffers.end()) {
            storageBuffers.emplace_back(buffer.name);
        }
    }

    for (const Block& block : layout.blocks) {
        if (isEngineBlock(block.name) || layout.isConversion(block.slot)) {
            continue;
        }

        const auto known = std::ranges::find(blocks, block.name, &Shader::Block::name);
        if (known == blocks.end()) {
            throw ShaderPackageError(ShaderPackageError::Problem::MaterialBlock);
        }

        if (known->slot != block.slot || known->size != block.size) {
            throw ShaderPackageError(ShaderPackageError::Problem::MaterialBlock);
        }
    }

    for (const TextureInfo& texture : layout.textures) {
        if (!isEngineTexture(texture.name) && !layout.isChroma(texture.slot) && std::ranges::find(textures, texture.name, &Shader::TextureSlot::name) == textures.end()) {
            textures.push_back({.name = std::string(texture.name), .slot = texture.slot, .type = texture.type, .sampleType = texture.sampleType, .multisampled = texture.multisampled});
        }
    }
}

// The bindings of the shader library are those whose names the library owns.
std::vector<ShaderResource::LibraryBinding> ShaderResource::readLibraryBindings(const LayoutInfo& layout) {
    using Kind = LibraryBinding::Kind;
    std::vector<LibraryBinding> library;
    for (const Block& block : layout.blocks) {
        if (isEngineBlock(block.name)) {
            library.push_back({.kind = Kind::Block, .name = block.name, .slot = block.slot, .size = block.size});
        }
    }

    for (const StorageInfo& buffer : layout.storageBuffers) {
        if (isEngineBlock(buffer.name)) {
            library.push_back({.kind = Kind::StorageBuffer, .name = buffer.name, .slot = buffer.slot, .size = buffer.size, .stride = buffer.stride});
        }
    }

    for (const TextureInfo& texture : layout.textures) {
        if (isEngineTexture(texture.name)) {
            library.push_back({.kind = Kind::Texture, .name = texture.name, .slot = texture.slot, .type = static_cast<int>(texture.type), .sampleType = static_cast<int>(texture.sampleType)});
        }
    }

    for (const SamplerInfo& sampler : layout.samplers) {
        if (sampler.name.starts_with(kEnginePrefix)) {
            library.push_back({.kind = Kind::Sampler, .name = sampler.name, .slot = sampler.slot, .type = static_cast<int>(sampler.type)});
        }
    }

    return library;
}

// The reflections and the interfaces are checked once each, however many programs share them, and the programs point at them.
void ShaderResource::read(std::shared_ptr<const ShaderPackage> read) {
    name = read->getName();
    for (const ShaderPackage::Property& property : read->getProperties()) {
        const std::optional<Shader::Property::Range> range = property.ranged ? std::optional(Shader::Property::Range{.minimum = property.minimum, .maximum = property.maximum}) : std::nullopt;
        properties.push_back({.name = std::string(property.name), .color = property.color, .range = range, .options = {property.options.begin(), property.options.end()}, .unit = std::string(property.unit), .group = std::string(property.group)});
    }

    // The names that the programs read repeat across the reflections, so they are gathered as views and only the distinct ones are copied.
    std::vector<std::string_view> usedUniforms;
    for (const ShaderPackage::Layout& layout : read->getLayouts()) {
        readMaterialBlocks(layout);
        readUsedUniforms(layout, usedUniforms);
    }

    std::ranges::sort(usedUniforms);
    const auto repeatedUniforms = std::ranges::unique(usedUniforms);
    readUniforms.assign(usedUniforms.begin(), repeatedUniforms.begin());

    layouts.reserve(read->getLayouts().size());
    layoutLibraries.reserve(read->getLayouts().size());
    for (const ShaderPackage::Layout& layout : read->getLayouts()) {
        layouts.push_back(readLayout(layout));
        readMaterialBindings(layouts.back());
        layoutLibraries.push_back(readLibraryBindings(layouts.back()));
        library.insert(library.end(), layoutLibraries.back().begin(), layoutLibraries.back().end());
    }

    std::ranges::sort(library);
    const auto repeatedBindings = std::ranges::unique(library);
    library.erase(repeatedBindings.begin(), repeatedBindings.end());

    const std::vector<ShaderPackage::Feature>& features = read->getFeatures();
    for (std::size_t bit = 0; bit < features.size(); ++bit) {
        if (!features[bit].constant.empty()) {
            constantFeatures |= std::uint64_t{1} << bit;
        }
    }

    std::map<std::tuple<std::size_t, std::size_t, std::uint8_t>, std::size_t> places;
    programs.reserve(read->getPrograms().size());
    for (const ShaderPackage::Program& program : read->getPrograms()) {
        if (!programs.emplace(program.name, readProgram(*read, program, places)).second) {
            throw ShaderPackageError(ShaderPackageError::Problem::Structure);
        }
    }

    package = std::move(read);
}

const ShaderResource::ProgramInfo& ShaderResource::getInfo(std::string_view program) const {
    const auto found = programs.find(program);
    if (found == programs.end()) {
        throw std::invalid_argument(std::format("The shader \"{}\" has no \"{}\" program.", name, program));
    }

    return found->second;
}

ShaderResource::Binding ShaderResource::findBinding(const std::vector<Binding>& bindings, int slot) noexcept {
    const auto found = std::ranges::find(bindings, slot, &Binding::slot);
    return found == bindings.end() ? Binding{.slot = slot} : *found;
}

// A SPIR-V module and the code of a port hold whole words of four bytes, which the decode checks once, off the frame thread.
ShaderResource::ProgramCode ShaderResource::decode(const ShaderPackage& package, const Target& target, bool compute, gpu::Language language) {
    ProgramCode code;
    if (compute) {
        code.compute = package.getSource(target.compute);
    } else {
        code.vertex = package.getSource(target.vertex);
        code.fragment = package.getSource(target.fragment);
    }

    for (const ShaderPackage::SourceBytes* bytes : {&code.vertex, &code.fragment, &code.compute}) {
        if (language == gpu::Language::Spirv && bytes->code.size() % 4 != 0) {
            throw ShaderPackageError(ShaderPackageError::Problem::Code);
        }
    }

    return code;
}

gpu::Device::StageCode ShaderResource::describeStage(const ShaderPackage::SourceBytes& bytes, std::string_view entry, std::string_view profile, gpu::Language language) {
    if (isBinary(language)) {
        return {.bytecode = bytes.code, .entry = entry};
    }

    // A Metal stage hands the device its library as its bytecode next to its source, which keys the library.
    const std::string_view text(reinterpret_cast<const char*>(bytes.code.data()), bytes.code.size());
    return {.source = text, .bytecode = bytes.library, .entry = entry, .profile = profile};
}

void ShaderResource::describe(const ProgramInfo& program, const ProgramCode& code, const gpu::Device& device, std::string_view label, Described& described) const {
    const gpu::Language language = device.getLanguage();
    const std::optional<Target> target = findTarget(program, device);
    if (!target) {
        throw std::invalid_argument(std::format("The shader program \"{}\" has no code for the graphics API that this device draws with. Run the app with \"haylen app run\", which compiles its shaders again.", label));
    }

    const LayoutInfo& layout = layouts[target->layout];
    const InterfaceInfo& interface = interfaces[target->interfaceIndex];
    for (const Attribute& attribute : layout.attributes) {
        described.attributes.push_back({.location = attribute.location, .name = attribute.name});
    }

    for (const Block& block : layout.blocks) {
        const Binding found = findBinding(interface.blockBindings, block.slot);
        gpu::Device::BlockBinding binding{.slot = block.slot, .stages = block.stages, .size = block.size, .binding = found.binding, .set = found.set};
        if (const auto glsl = std::ranges::find(interface.glslBlocks, block.slot, &GlslBlock::slot); glsl != interface.glslBlocks.end()) {
            binding.glslName = glsl->name;
        }

        described.blocks.push_back(binding);
    }

    for (const StorageInfo& buffer : layout.storageBuffers) {
        const Binding found = findBinding(interface.storageBindings, buffer.slot);
        described.storageBuffers.push_back({.slot = buffer.slot, .stage = buffer.stage, .size = buffer.size, .stride = buffer.stride, .binding = found.binding, .set = found.set, .writable = buffer.writable});
    }

    // A format that no pixel format of Haylen holds never reaches a program, since making the program refuses it first.
    for (const ImageInfo& image : layout.images) {
        const Binding found = findBinding(interface.imageBindings, image.slot);
        described.storageImages.push_back({.slot = image.slot, .type = image.type, .format = image.format.value_or(gpu::Device::PixelFormat::Rgba8), .readable = image.readable, .binding = found.binding, .set = found.set});
    }

    for (const TextureInfo& texture : layout.textures) {
        const Binding found = findBinding(interface.textureBindings, texture.slot);
        described.textures.push_back({.slot = texture.slot, .stage = texture.stage, .type = texture.type, .sampleType = texture.sampleType, .multisampled = texture.multisampled, .binding = found.binding, .set = found.set});
    }

    for (const SamplerInfo& sampler : layout.samplers) {
        const Binding found = findBinding(interface.samplerBindings, sampler.slot);
        described.samplers.push_back({.slot = sampler.slot, .stage = sampler.stage, .type = sampler.type, .binding = found.binding, .set = found.set});
    }

    for (const Pair& pair : layout.pairs) {
        described.pairs.push_back({.stage = pair.stage, .texture = pair.texture, .sampler = pair.sampler, .glslName = pair.name});
    }

    described.desc.attributes = described.attributes;
    described.desc.blocks = described.blocks;
    described.desc.storageBuffers = described.storageBuffers;
    described.desc.storageImages = described.storageImages;
    described.desc.textures = described.textures;
    described.desc.samplers = described.samplers;
    described.desc.pairs = described.pairs;
    described.desc.frames = layout.frames;
    described.desc.views = (program.requirements & ShaderPackage::kMultiviewRequirement) != 0 ? gpu::Device::kMultiviewViews : 1;
    described.desc.constants = program.key & constantFeatures;
    described.desc.label = label;

    // The device of the headless platform runs no code, so a compute program reaches it with the entry of its stage alone.
    if (program.compute) {
        described.desc.workgroupSize = layout.workgroupSize;
        described.desc.compute = language != gpu::Language::None ? describeStage(code.compute, interface.computeEntry, interface.computeProfile, language) : gpu::Device::StageCode{.entry = interface.computeEntry};
        return;
    }

    if (language != gpu::Language::None) {
        described.desc.vertex = describeStage(code.vertex, interface.vertexEntry, interface.vertexProfile, language);
        described.desc.fragment = describeStage(code.fragment, interface.fragmentEntry, interface.fragmentProfile, language);
    }
}

const ShaderResource::Decode& ShaderResource::request(gpu::Device& device, core::SerialQueue& preparations, std::string_view program) {
    // A decode for the language of a device that another one replaced serves the new device only when both read the same language.
    const gpu::Language language = device.getLanguage();
    const auto found = decodes.find(program);
    if (found != decodes.end() && found->second.language == language) {
        return found->second;
    }

    // A program without code for the language decodes nothing, and making it reports the missing code.
    const ProgramInfo& info = getInfo(program);
    const std::optional<Target> target = info.targets[static_cast<std::size_t>(language)];
    auto outcome = std::make_shared<Outcome>();
    // clang-format off
    core::TaskHandle task = preparations.post([read = package, target, compute = info.compute, language, outcome] {
        ProgramCode code;
        std::exception_ptr failure;
        try {
            if (target) {
                code = decode(*read, *target, compute, language);
            }
        } catch (...) {
            failure = std::current_exception();
        }

        {
            const std::scoped_lock lock(outcome->mutex);
            outcome->code = std::move(code);
            outcome->failure = failure;
            outcome->done = true;
        }

        outcome->finished.notify_all();
    });
    // clang-format on
    return decodes.insert_or_assign(std::string(program), Decode{.language = language, .task = std::move(task), .outcome = std::move(outcome)}).first->second;
}

// A platform with workers decodes there while the frame thread waits, and a page, whose one thread runs every job, runs the decode in the wait.
void ShaderResource::wait(const Decode& decode) {
    if (!port::Contract::hasThreads()) {
        decode.task.wait();
        return;
    }

    std::unique_lock lock(decode.outcome->mutex);
    decode.outcome->finished.wait(lock, [&decode] { return decode.outcome->done; });
}

bool ShaderResource::hasRequirements(const ProgramInfo& program, const gpu::Device::Capabilities& capabilities) noexcept {
    const bool subgroups = (program.requirements & ShaderPackage::kSubgroupsRequirement) == 0 || capabilities.subgroups;
    const bool multiview = (program.requirements & ShaderPackage::kMultiviewRequirement) == 0 || capabilities.multiview;
    return subgroups && multiview && (!program.compute || capabilities.compute);
}

void ShaderResource::checkRequirements(const ProgramInfo& program, const gpu::Device& device, std::string_view label) const {
    const gpu::Device::Capabilities& capabilities = device.getCapabilities();
    const std::string_view api = core::EnumNames<gpu::Api>::name(device.getApi());
    if ((program.requirements & ShaderPackage::kSubgroupsRequirement) != 0 && !capabilities.subgroups) {
        throw std::runtime_error(std::format("The shader \"{}\" calls the subgroup functions of the program \"{}\", which the graphics API \"{}\" of this device lacks. Check \"subgroups\" of \"graphics.capabilities()\" before drawing with it.", name, label, api));
    }

    if ((program.requirements & ShaderPackage::kMultiviewRequirement) != 0 && !capabilities.multiview) {
        throw std::runtime_error(std::format("The shader \"{}\" reads the view index of a pass of two views in the program \"{}\", which the graphics API \"{}\" of this device lacks. Check \"multiview\" of \"graphics.capabilities()\" before drawing with it.", name, label, api));
    }

    if (program.compute && !capabilities.compute) {
        throw std::runtime_error(std::format("The shader \"{}\" holds \"{}\" as a compute program, and the graphics API \"{}\" of this device runs no compute programs. Check \"compute\" of \"graphics.capabilities()\" before dispatching it.", name, label, api));
    }
}

void ShaderResource::prepare(gpu::Device& device, core::SerialQueue& preparations, std::string_view program) {
    const ProgramInfo& info = getInfo(program);
    const gpu::Language language = device.getLanguage();
    if (!hasRequirements(info, device.getCapabilities()) || !info.targets[static_cast<std::size_t>(language)]) {
        return;
    }

    const auto decoded = decodes.find(program);
    if (decoded == decodes.end() || decoded->second.language != language || decoded->second.preparation) {
        return;
    }

    Described described;
    describe(info, decoded->second.outcome->code, device, program, described);
    decoded->second.preparation = device.prepareProgram(described.desc, preparations);
}

bool ShaderResource::isProgramReady(gpu::Device& device, core::SerialQueue& preparations, std::string_view program) {
    if (compiled.contains(program)) {
        return true;
    }

    checkProgram(device, program);
    const Decode& decoded = request(device, preparations, program);
    if (!decoded.task.isDone()) {
        return false;
    }

    if (decoded.outcome->failure) {
        return true;
    }

    // A device prepares nothing of a program without code of its language, such as the device of the headless platform, which runs no language.
    prepare(device, preparations, program);
    return !decoded.preparation || decoded.preparation->isDone();
}

// A program that requires what the device lacks holds no code of its language, so the sentence names the capability before the code is looked for.
void ShaderResource::checkProgram(const gpu::Device& device, std::string_view program) const {
    checkRequirements(getInfo(program), device, program);
    const gpu::Device::Capabilities& capabilities = device.getCapabilities();
    const std::string_view api = core::EnumNames<gpu::Api>::name(device.getApi());
    const LayoutInfo& layout = getLayout(program, device);
    const bool samplesCubeArrays = std::ranges::find(layout.textures, gpu::Device::TextureType::CubeArray, &TextureInfo::type) != layout.textures.end();
    if (samplesCubeArrays && !capabilities.cubeArrays) {
        throw std::runtime_error(std::format("The shader \"{}\" samples a texture of the kind \"cubeArray\", which the graphics API \"{}\" of this device lacks. Check \"cubeArrays\" of \"graphics.capabilities()\" before drawing with it.", name, api));
    }

    const bool readsSamples = std::ranges::find(layout.textures, true, &TextureInfo::multisampled) != layout.textures.end();
    if (readsSamples && !capabilities.multisampledTextures) {
        throw std::runtime_error(std::format("The shader \"{}\" reads the samples of a multisampled texture, which the graphics API \"{}\" of this device lacks. Check \"multisampledTextures\" of \"graphics.capabilities()\" before drawing with it.", name, api));
    }

    // Haylen holds no pixel format of integers or of signed normalized values, so a compute program that writes a storage image in one is refused before the device sees it.
    const bool unheldFormat = std::ranges::any_of(layout.images, [](const ImageInfo& image) { return !image.format.has_value(); });
    if (unheldFormat) {
        throw std::invalid_argument(std::format("The compute program \"{}\" of the shader \"{}\" writes a storage image in a format of integers or of signed normalized values, which no texture of Haylen holds. Declare its storage images as \"rgba32f\", \"rgba16f\", \"r32f\" or \"rgba8\".", program, name));
    }

    // clang-format off
    const auto integers = std::ranges::find_if(layout.textures, [](const TextureInfo& texture) {
        return texture.sampleType == gpu::Device::SampleType::SignedInteger || texture.sampleType == gpu::Device::SampleType::UnsignedInteger;
    });
    // clang-format on
    if (integers != layout.textures.end()) {
        throw std::invalid_argument(std::format("The program \"{}\" of the shader \"{}\" reads whole numbers from the texture \"{}\", which no texture of Haylen holds. Declare it as a texture of floats, such as \"texture2D\", and turn what it reads into whole numbers.", program, name, integers->name));
    }
}

const Shader::Program& ShaderResource::getProgram(gpu::Device& device, core::SerialQueue& preparations, std::string_view program) {
    if (const auto found = compiled.find(program); found != compiled.end()) {
        return found->second;
    }

    checkProgram(device, program);

    // The frame thread never decodes the code itself: it waits for the decode that the queue of preparations runs, which a worker takes at once unless every worker is busy.
    const Decode decoded = request(device, preparations, program);
    wait(decoded);
    if (decoded.outcome->failure) {
        std::rethrow_exception(decoded.outcome->failure);
    }

    const ProgramInfo& info = getInfo(program);
    const LayoutInfo& layout = getLayout(program, device);
    const std::string label = std::format("{}/{}", name, program);
    Described described;
    describe(info, decoded.outcome->code, device, label, described);

    Shader::Program made;
    made.program = GpuObject<gpu::Device::Program>(graveyard, device.makeProgram(described.desc));
    made.compute = info.compute;
    made.workgroupSize = layout.workgroupSize;
    made.views = described.desc.views;
    // The device binds the chroma and the conversion of every stream frame, so the renderers bind neither.
    for (const Block& block : layout.blocks) {
        if (!layout.isConversion(block.slot)) {
            made.blockSizes[static_cast<std::size_t>(block.slot)] = block.size;
            made.blocks.push_back(block.slot);
        }
    }

    for (const StorageInfo& buffer : layout.storageBuffers) {
        made.storageBuffers.push_back(buffer.slot);
    }

    for (const ImageInfo& image : layout.images) {
        made.storageImages.push_back(image.slot);
    }

    for (const TextureInfo& texture : layout.textures) {
        if (!layout.isChroma(texture.slot)) {
            made.textures.push_back(texture.slot);
        }
    }

    for (const Pair& pair : layout.pairs) {
        if (!layout.isChroma(pair.texture) && std::ranges::find(made.samplers, pair.sampler, &std::pair<int, int>::first) == made.samplers.end()) {
            made.samplers.emplace_back(pair.sampler, pair.texture);
        }
    }

    // A sampler that no texture pairs with, such as the one of the sprite texture in a shader that never samples it, still needs a binding, so it takes the sampler of the texture at its own slot.
    for (const SamplerInfo& sampler : layout.samplers) {
        if (std::ranges::find(made.samplers, sampler.slot, &std::pair<int, int>::first) == made.samplers.end()) {
            made.samplers.emplace_back(sampler.slot, sampler.slot);
        }
    }

    // The device copied what it keeps of the code, so the chunks that hold it leave once no other program needs them.
    decodes.erase(decodes.find(program));
    return compiled.emplace(std::string(program), std::move(made)).first->second;
}

// What the lost device prepared went with it. Every program asks for its code before the first one waits, so the workers decode ahead of the frame thread.
void ShaderResource::restore(gpu::Device& device, core::SerialQueue& preparations, std::unordered_set<std::uint64_t>& restored) {
    for (auto& [program, decode] : decodes) {
        decode.preparation.reset();
    }

    for (const auto& [program, made] : compiled) {
        request(device, preparations, program);
    }

    for (const auto& [program, made] : compiled) {
        const Decode decoded = request(device, preparations, program);
        wait(decoded);
        if (decoded.outcome->failure) {
            std::rethrow_exception(decoded.outcome->failure);
        }

        const std::string label = std::format("{}/{}", name, program);
        Described described;
        describe(getInfo(program), decoded.outcome->code, device, label, described);
        described.desc.kept = made.program.get();
        restored.insert(device.makeProgram(described.desc).id);
        decodes.erase(program);
    }
}

// The pipelines go before the programs they were made from, and the graveyard destroys them in that order too.
void ShaderResource::release() noexcept {
    pipelines.clear();
    compiled.clear();
}

} // namespace haylen::graphics
