#include "3d/particles/GpuSimulation3D.hpp"

#include <algorithm>
#include <bit>

#include "3d/particles/EmitterCheck3D.hpp"
#include "3d/particles/GpuCloth3D.hpp"
#include "3d/particles/GpuFluid3D.hpp"
#include "haylen/3d/graphics/Copies3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/WrittenCopies3D.hpp"
#include "haylen/3d/particles/HeightField3D.hpp"
#include "haylen/3d/particles/VectorField3D.hpp"
#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuAlgorithms.hpp"
#include "haylen/graphics/Shader.hpp"
#include "math/HalfFloat.hpp"

namespace haylen::particles3d {

template <typename Name> std::vector<std::string_view> GpuSimulation3D::getNames() {
    std::vector<std::string_view> names;
    for (const auto& named : core::EnumNames<Name>::kNames) {
        names.push_back(named.first);
    }

    return names;
}

GpuSimulation3D::GpuSimulation3D(graphics::Device& device, graphics::FrameComposer& composer, const graphics3d::Shaders3D& shaderPackages) : refusal(graphics::ComputePrograms::getRefusal(device.getGpu().getCapabilities(), kNeeds)), shaders(shaderPackages), programs(device, composer, "particles3d", getNames<Program>(), [this] { return shaders.get("particles3d"); }), fluidPrograms(device, composer, "fluid3d", getNames<GpuFluid3D::Program>(), [this] { return shaders.get("fluid3d"); }), clothPrograms(device, composer, "cloth3d", getNames<GpuCloth3D::Program>(), [this] { return shaders.get("cloth3d"); }), moduleKernels(device) {
    // What moves the particles went with a lost device, so the next emitter that asks for it makes it again.
    // clang-format off
    device.follow({.refill = [this] {
        grounds.clear();
        solids.clear();
        vectors.clear();
        noGround = {};
        noVectors = {};
        noDepth = {};
    }}, following.getLifetime());
    // clang-format on
}

GpuSimulation3D::~GpuSimulation3D() = default;

void GpuSimulation3D::noteCpuSimulation() {
    if (noted || !refusal) {
        return;
    }

    noted = true;
    core::Log::warning("The 3D particles that ask for the simulation \"gpu\" simulate on the CPU, since {}.", *refusal);
}

// The copies take the most bytes of every buffer that holds something of each particle.
std::size_t GpuSimulation3D::getMaxParticles() const noexcept {
    if (refusal) {
        return graphics3d::Copies3D::kMaxCount;
    }

    return std::min(EmitterCheck3D::kMaxGpuParticles, programs.getDevice().getGpu().getCapabilities().maxStorageBufferSize / graphics3d::WrittenCopies3D::kRecordSize);
}

void GpuSimulation3D::noteFewerParticles(std::size_t asked) {
    if (notedFewer) {
        return;
    }

    notedFewer = true;
    core::Log::warning("An emitter of 3D particles asks for {} particles and holds {}, the most that the {} simulates on this device.", asked, getMaxParticles(), refusal ? "CPU" : "GPU");
}

// Every program is asked, so all of them compile side by side, and no frame waits for the read of the shaders.
bool GpuSimulation3D::isReady(bool sorts, std::span<const graphics::ComputeProgram> modules) {
    shaders.preload();
    bool ready = shaders.isLoaded() && programs.isReady();
    if (sorts) {
        ready = programs.getComposer().getAlgorithms().isReady() && ready;
    }

    for (const graphics::ComputeProgram& module : modules) {
        ready = module.isReady(programs.getDevice()) && ready;
    }

    waiting = waiting || !ready;
    return ready;
}

bool GpuSimulation3D::isFluidReady() {
    shaders.preload();
    const std::array<bool, 2> ready{shaders.isLoaded() && fluidPrograms.isReady(), fluidPrograms.getComposer().getAlgorithms().isReady()};
    waiting = waiting || !ready[0] || !ready[1];
    return ready[0] && ready[1];
}

bool GpuSimulation3D::isClothReady(bool sorts) {
    shaders.preload();
    bool ready = shaders.isLoaded() && clothPrograms.isReady();
    if (sorts) {
        ready = clothPrograms.getComposer().getAlgorithms().isReady() && ready;
    }

    waiting = waiting || !ready;
    return ready;
}

graphics::Buffer GpuSimulation3D::makeGround(std::span<const std::uint32_t> words) {
    return programs.getDevice().createBuffer(std::as_bytes(words), {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-particles3d-ground", .announcesLoss = false});
}

// The header of a ground names its samples, its scale and whether it has holes, as `particles3d_ground` reads them, while each step says where the ground stands.
std::array<std::uint32_t, GpuSimulation3D::kGroundHeader> GpuSimulation3D::makeGroundHeader(const physics3d::CollisionShape3D::HeightField& field) noexcept {
    // clang-format off
    return {
        static_cast<std::uint32_t>(field.sampleCount),
        std::bit_cast<std::uint32_t>(field.scale.x), std::bit_cast<std::uint32_t>(field.scale.y), std::bit_cast<std::uint32_t>(field.scale.z),
        field.holes.empty() ? 0U : 1U,
        0U, 0U, 0U,
    };
    // clang-format on
}

graphics::ComputeProgram::Resource GpuSimulation3D::getNoGround() {
    if (!noGround.isValid()) {
        noGround = makeGround(std::array<std::uint32_t, kGroundHeader>{});
    }

    return {.buffer = noGround};
}

graphics::ComputeProgram::Resource GpuSimulation3D::getGround(const std::shared_ptr<const HeightField3D>& heights) {
    if (!heights) {
        return getNoGround();
    }

    std::erase_if(grounds, [](const Ground& ground) { return ground.heights.expired(); });
    const auto found = std::ranges::find_if(grounds, [&heights](const Ground& ground) { return ground.heights.lock() == heights; });
    if (found == grounds.end()) {
        const physics3d::CollisionShape3D::HeightField& field = heights->getField();
        const std::size_t samples = field.heights.size();
        std::vector<std::uint32_t> words(kGroundHeader + samples + (samples + 31) / 32, 0U);
        std::ranges::copy(makeGroundHeader(field), words.begin());
        for (std::size_t sample = 0; sample < samples; ++sample) {
            words[kGroundHeader + sample] = std::bit_cast<std::uint32_t>(field.heights[sample]);
        }

        for (const std::uint32_t hole : field.holes) {
            words[kGroundHeader + samples + hole / 32] |= 1U << (hole % 32);
        }

        return {.buffer = grounds.emplace_back(Ground{.heights = heights, .buffer = makeGround(words)}).buffer};
    }

    return {.buffer = found->buffer};
}

// The header names the samples along each axis, their spacing and the place of the first one, and two distances share each word after it.
void GpuSimulation3D::packSolid(const procedural3d::DistanceField3D& field) {
    const procedural3d::DistanceField3D::Options& options = field.getOptions();
    const math::Vec3 lowest = field.getBounds().min;
    const std::span<const float> distances = field.getValues();
    // clang-format off
    const std::array<std::uint32_t, kGroundHeader> header{
        static_cast<std::uint32_t>(options.width), static_cast<std::uint32_t>(options.height), static_cast<std::uint32_t>(options.depth), std::bit_cast<std::uint32_t>(options.spacing),
        std::bit_cast<std::uint32_t>(lowest.x), std::bit_cast<std::uint32_t>(lowest.y), std::bit_cast<std::uint32_t>(lowest.z), 0U,
    };
    // clang-format on
    const std::size_t pairs = distances.size() / 2;
    solidWords.resize(kGroundHeader + pairs + distances.size() % 2);
    std::ranges::copy(header, solidWords.begin());

    const std::span<std::uint32_t> words = std::span(solidWords).subspan(kGroundHeader);
    for (std::size_t pair = 0; pair < pairs; ++pair) {
        const std::uint32_t low = math::HalfFloat::fromFloat(distances[pair * 2]);
        const std::uint32_t high = math::HalfFloat::fromFloat(distances[pair * 2 + 1]);
        words[pair] = low | high << 16U;
    }

    if (distances.size() % 2 != 0) {
        words[pairs] = math::HalfFloat::fromFloat(distances.back());
    }
}

graphics::ComputeProgram::Resource GpuSimulation3D::getSolid(const std::shared_ptr<const procedural3d::DistanceField3D>& field) {
    if (!field) {
        return getNoGround();
    }

    std::erase_if(solids, [](const Solid& solid) { return solid.field.expired(); });
    auto solid = std::ranges::find_if(solids, [&field](const Solid& held) { return held.field.lock() == field; });
    if (solid == solids.end()) {
        solid = solids.insert(solid, Solid{.field = field});
    }

    if (solid->revision != field->getRevision()) {
        packSolid(*field);
        programs.writeWords(solid->words, solidWords, "haylen-particles3d-ground");
        solid->revision = field->getRevision();
    }

    return programs.readWords(solid->words);
}

graphics::Texture GpuSimulation3D::makeVectors(int width, int height, int depth, std::span<const math::Vec3> values) {
    std::vector<std::array<std::uint16_t, 4>> texels;
    texels.reserve(values.size());
    for (const math::Vec3& value : values) {
        texels.push_back({math::HalfFloat::fromFloat(value.x), math::HalfFloat::fromFloat(value.y), math::HalfFloat::fromFloat(value.z), std::uint16_t{0}});
    }

    const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(std::span(texels))};
    return programs.getDevice().createTexture(graphics::Device::TextureData{.type = gpu::Device::TextureType::Volume, .width = width, .height = height, .depth = depth, .format = gpu::Device::PixelFormat::Rgba16Float, .levels = levels}, {.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
}

const graphics::Texture& GpuSimulation3D::getVectors(const std::shared_ptr<const VectorField3D>& field) {
    if (!field) {
        if (!noVectors.isValid()) {
            noVectors = makeVectors(1, 1, 1, std::array<math::Vec3, 1>{});
        }

        return noVectors;
    }

    std::erase_if(vectors, [](const Vectors& made) { return made.field.expired(); });
    const auto found = std::ranges::find_if(vectors, [&field](const Vectors& made) { return made.field.lock() == field; });
    if (found != vectors.end()) {
        return found->texture;
    }

    const VectorField3D::Options& options = field->getOptions();
    vectors.push_back({.field = field, .texture = makeVectors(options.width, options.height, options.depth, field->getValues())});
    return vectors.back().texture;
}

const graphics::Texture& GpuSimulation3D::getNoDepth() {
    if (!noDepth.isValid()) {
        static constexpr std::array<float, 1> kNothing{};
        const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(std::span(kNothing))};
        noDepth = programs.getDevice().createTexture(graphics::Device::TextureData{.type = gpu::Device::TextureType::Flat, .width = 1, .height = 1, .format = gpu::Device::PixelFormat::R32Float, .levels = levels}, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    }

    return noDepth;
}

} // namespace haylen::particles3d
