#include "haylen/graphics/Shader.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "graphics/DeviceState.hpp"
#include "graphics/ShaderResource.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/ShaderPackageError.hpp"
#include "haylen/io/MemoryReader.hpp"

namespace haylen::graphics {

std::uint32_t Shader::getArrayStride(UniformType type) noexcept {
    const auto bytes = static_cast<std::uint32_t>(getComponentCount(type)) * 4U;
    return (bytes + 15U) / 16U * 16U;
}

int Shader::getComponentCount(UniformType type) noexcept {
    switch (type) {
    case UniformType::Float:
    case UniformType::Int:
        return 1;
    case UniformType::Vec2:
    case UniformType::IVec2:
        return 2;
    case UniformType::Vec3:
    case UniformType::IVec3:
        return 3;
    case UniformType::Vec4:
    case UniformType::IVec4:
        return 4;
    case UniformType::Mat4:
        return 16;
    }

    return 1;
}

Shader Shader::open(std::unique_ptr<io::PackageReader> reader, std::string_view file, std::span<const Default> defaults) {
    auto resource = std::make_shared<ShaderResource>();
    try {
        resource->read(ShaderPackage::open(std::move(reader)));
    } catch (const ShaderPackageError& error) {
        throw ShaderPackageError(error.getProblem(), file);
    }

    Shader shader(std::move(resource));
    for (const Default& value : defaults) {
        shader.resource->defaults.set(shader, value.name, value.numbers);
    }

    return shader;
}

Shader Shader::load(io::PackageReader& reader, std::string_view file, gpu::Language language) {
    auto resource = std::make_shared<ShaderResource>();
    try {
        resource->read(ShaderPackage::load(reader, ShaderResource::findTarget(language)));
    } catch (const ShaderPackageError& error) {
        throw ShaderPackageError(error.getProblem(), file);
    }

    return Shader(std::move(resource));
}

Shader Shader::parse(std::vector<std::uint8_t> bytes, std::string_view file) {
    return open(std::make_unique<io::MemoryReader>(std::make_shared<const std::vector<std::uint8_t>>(std::move(bytes))), file);
}

Shader Shader::parse(std::span<const std::uint8_t> bytes, std::string_view file) {
    return parse(std::vector<std::uint8_t>(bytes.begin(), bytes.end()), file);
}

bool Shader::isWaiting() const {
    return getChecked().package->isWaiting();
}

bool Shader::isWaiting(Device& device) const {
    return getChecked().package->isWaiting(ShaderResource::findTarget(device.getGpu().getLanguage()));
}

void Shader::checkCode() const {
    getChecked().package->checkCode();
}

void Shader::checkCode(Device& device) const {
    getChecked().package->checkCode(ShaderResource::findTarget(device.getGpu().getLanguage()));
}

const ShaderResource& Shader::getChecked() const {
    return getWritable();
}

ShaderResource& Shader::getWritable() const {
    if (!resource) {
        throw std::logic_error("The shader handle is empty.");
    }

    return *resource;
}

const std::string& Shader::getName() const {
    return getChecked().name;
}

const std::vector<Shader::Block>& Shader::getBlocks() const {
    return getChecked().blocks;
}

const std::vector<Shader::Uniform>& Shader::getUniforms() const {
    return getChecked().uniforms;
}

const std::vector<Shader::TextureSlot>& Shader::getTextures() const {
    return getChecked().textures;
}

const std::vector<std::string>& Shader::getStorageBuffers() const {
    return getChecked().storageBuffers;
}

const std::vector<std::string>& Shader::getReadUniforms() const {
    return getChecked().readUniforms;
}

bool Shader::readsUniform(std::string_view name) const {
    const std::vector<std::string>& read = getChecked().readUniforms;
    return std::ranges::binary_search(read, name, std::less<>{});
}

const Shader::Uniform* Shader::findUniform(std::string_view name) const {
    const std::vector<Uniform>& uniforms = getChecked().uniforms;
    const auto found = std::find_if(uniforms.begin(), uniforms.end(), [name](const Uniform& uniform) { return uniform.name == name; });
    return found == uniforms.end() ? nullptr : &*found;
}

const std::vector<Shader::Property>& Shader::getProperties() const {
    return getChecked().properties;
}

const Shader::Property* Shader::findProperty(std::string_view name) const {
    const std::vector<Property>& properties = getChecked().properties;
    const auto found = std::ranges::find(properties, name, &Property::name);
    return found == properties.end() ? nullptr : &*found;
}

const Shader::TextureSlot* Shader::findTexture(std::string_view name) const {
    const std::vector<TextureSlot>& textures = getChecked().textures;
    const auto found = std::find_if(textures.begin(), textures.end(), [name](const TextureSlot& texture) { return texture.name == name; });
    return found == textures.end() ? nullptr : &*found;
}

bool Shader::hasProgram(std::string_view name) const {
    return getChecked().programs.contains(name);
}

std::vector<std::string> Shader::getSourcePrograms() const {
    std::vector<std::string> names;
    for (const auto& [name, info] : getChecked().programs) {
        if (std::ranges::find(names, info.program) == names.end()) {
            names.emplace_back(info.program);
        }
    }

    std::ranges::sort(names);
    return names;
}

std::optional<std::string> Shader::findVariant(std::string_view program, std::span<const std::string_view> features) const {
    const auto* found = getChecked().findVariant(program, features);
    return found == nullptr ? std::nullopt : std::optional<std::string>(found->first);
}

std::uint32_t Shader::getProgramNumber(std::string_view program) const {
    return getChecked().getInfo(program).number;
}

std::optional<std::uint32_t> Shader::findVariantNumber(std::string_view program, std::span<const std::string_view> features) const {
    const auto* found = getChecked().findVariant(program, features);
    return found == nullptr ? std::nullopt : std::optional<std::uint32_t>(found->second.number);
}

std::vector<std::string_view> Shader::getFeatures() const {
    const ShaderResource& shader = getChecked();
    std::uint64_t taken = 0;
    for (const auto& [name, info] : shader.programs) {
        taken |= info.key;
    }

    std::vector<std::string_view> names;
    const std::vector<ShaderPackage::Feature>& declared = shader.package->getFeatures();
    for (std::size_t index = 0; index < declared.size(); ++index) {
        if ((taken & (std::uint64_t{1} << index)) != 0) {
            names.emplace_back(declared[index].name);
        }
    }

    return names;
}

std::vector<std::string_view> Shader::getTakenFeatures() const {
    const ShaderPackage& package = *getChecked().package;
    return package.getFeatureNames(package.getTaken());
}

std::optional<std::vector<std::string_view>> Shader::getGraphFeatures() const {
    return getChecked().package->getGraphFeatures();
}

std::vector<std::string_view> Shader::getProgramFeatures(std::string_view program) const {
    const ShaderResource& shader = getChecked();
    return shader.package->getFeatureNames(shader.getInfo(program).key);
}

std::vector<std::vector<std::string_view>> Shader::getVariants(std::string_view program) const {
    const ShaderResource& shader = getChecked();
    std::vector<std::vector<std::string_view>> variants;
    for (const auto& [name, info] : shader.programs) {
        if (info.program == program) {
            variants.push_back(shader.package->getFeatureNames(info.key));
        }
    }

    return variants;
}

std::uint32_t Shader::getVersion() const {
    return getChecked().version;
}

// The programs of a shader go to the graveyard of the device that made them, once its contents change or its last handle goes.
const Shader::Program& Shader::getProgram(Device& device, std::string_view program, int views) const {
    ShaderResource& shader = getWritable();
    if (shader.graveyard.expired()) {
        shader.graveyard = device.state->graveyard;
        device.state->shaders.add(resource);
    }

    const std::size_t before = shader.compiled.size();
    const Program& made = shader.getProgram(device.getGpu(), device.getPreparations(), program);
    if (shader.compiled.size() != before) {
        device.keepShaderCode(shader);
    }

    if (made.views == views) {
        return made;
    }

    if (made.views != 1) {
        throw std::runtime_error(std::format("The shader \"{}\" draws the program \"{}\" only in passes of two views, since its vertex stage requires \"multiview\", and it is drawn in a pass of one view here. Draw it with a shader whose stages require no \"multiview\".", shader.name, program));
    }

    throw std::runtime_error(std::format("The shader \"{}\" draws the program \"{}\" in passes of one view, and it is drawn in a pass of {} views here. Declare \"@requires multiview\" in its vertex stage.", shader.name, program, views));
}

bool Shader::isProgramReady(Device& device, std::string_view program) const {
    ShaderResource& shader = getWritable();
    if (!shader.decodes.contains(program)) {
        request(device, program);
    }

    return shader.isProgramReady(device.getGpu(), device.getPreparations(), program);
}

std::optional<int> Shader::findAttribute(Device& device, std::string_view program, std::string_view input) const {
    const ShaderResource& shader = getChecked();
    const ShaderResource::Attribute* attribute = shader.getLayout(program, device.getGpu()).findAttribute(input);
    return attribute != nullptr ? std::optional(attribute->location) : std::nullopt;
}

void Shader::request(Device& device, std::string_view program) const {
    ShaderResource& shader = getWritable();
    if (shader.compiled.contains(program)) {
        return;
    }

    const ShaderResource::Decode& decode = shader.request(device.getGpu(), device.getPreparations(), program);
    device.keepShaderCode(shader);
    device.prepareDecoded(resource, std::string(program), decode.task);
}

void Shader::prepare(Device& device) const {
    for (const auto& [name, info] : getChecked().programs) {
        request(device, name);
    }
}

void Shader::prepareWithout(Device& device, std::string_view feature) const {
    for (const auto& [name, info] : getChecked().programs) {
        const std::vector<std::string_view> features = getProgramFeatures(name);
        if (std::ranges::find(features, feature) == features.end()) {
            request(device, name);
        }
    }
}

gpu::Device::Pipeline Shader::findPipeline(std::uint64_t key) const {
    ShaderResource& shader = getWritable();
    const auto found = shader.pipelines.find(key);
    if (found == shader.pipelines.end()) {
        return {};
    }

    found->second.idleRounds = 0;
    return found->second.pipeline.get();
}

gpu::Device::Pipeline Shader::keepPipeline(std::uint64_t key, GpuObject<gpu::Device::Pipeline> pipeline) const {
    return getWritable().pipelines.insert_or_assign(key, ShaderResource::KeptPipeline{.pipeline = std::move(pipeline)}).first->second.pipeline.get();
}

bool Shader::sharesLibraryWith(Device& device, std::string_view program, std::span<const Shader> others) const {
    for (const ShaderResource::LibraryBinding& binding : getChecked().getLibrary(program, device.getGpu())) {
        const bool declared = std::ranges::any_of(others, [&binding](const Shader& other) { return std::ranges::binary_search(other.getChecked().reflections->library, binding); });
        if (!declared) {
            return false;
        }
    }

    return true;
}

void Shader::replace(const Shader& fresh) {
    const ShaderResource& source = fresh.getChecked();

    if (!resource) {
        throw std::logic_error("The shader handle is empty.");
    }

    ShaderResource& target = *resource;
    target.release();
    target.name = source.name;
    target.blocks = source.blocks;
    target.uniforms = source.uniforms;
    target.textures = source.textures;
    target.storageBuffers = source.storageBuffers;
    target.readUniforms = source.readUniforms;
    target.properties = source.properties;
    target.defaults = source.defaults;
    target.package = source.package;
    target.reflections = source.reflections;
    target.programs = source.programs;
    target.constantFeatures = source.constantFeatures;
    target.decodes.clear();
    ++target.version;
}

} // namespace haylen::graphics
