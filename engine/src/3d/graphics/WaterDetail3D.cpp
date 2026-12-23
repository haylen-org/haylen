#include "3d/graphics/WaterDetail3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <span>

#include "haylen/graphics/Device.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The buffer of the values holds every mip level after the first, a third of its texels more at most, since a program reads no image that it writes.
WaterDetail3D::WaterDetail3D(WaterKit3D& sharedKit, int side) : kit(sharedKit), size(side), steps(std::countr_zero(static_cast<unsigned>(side))) {
    graphics::Device& device = kit.getPrograms().getDevice();
    const std::size_t texels = static_cast<std::size_t>(size) * static_cast<std::size_t>(size) * kCascades;
    const graphics::Buffer::Options options{.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-waterwaves3d", .announcesLoss = false};
    seeds = device.createBuffer(texels * sizeof(math::Vec4), options);
    values = device.createBuffer(texels * 4 / 3 * 2 * sizeof(math::Vec4), options);
    foam = device.createBuffer(texels * sizeof(float), options);
    displacement = makeImage(kCascades * 2);
    slopes = makeImage(kCascades);

    // A new device holds none of the waves, so the next advance makes them again.
    // clang-format off
    device.follow({.refill = [this] {
        seeded = false;
        started = false;
    }}, following.getLifetime());
    // clang-format on
}

WaterDetail3D::~WaterDetail3D() = default;

graphics::Texture WaterDetail3D::makeImage(std::size_t layers) const {
    graphics::Texture::Options options;
    options.filter = graphics::Texture::Filter::Linear;
    options.setWrap(graphics::Texture::Wrap::Repeat);
    options.mipmaps = true;
    options.colorSpace = graphics::Texture::ColorSpace::Linear;
    options.announcesLoss = false;
    return kit.getPrograms().getDevice().createStorageTexture({.type = gpu::Device::TextureType::Array, .width = size, .height = size, .layers = static_cast<int>(layers), .format = gpu::Device::PixelFormat::Rgba16Float}, options);
}

// Each square starts where the one before it runs out of texels for its waves.
void WaterDetail3D::setSpectrum(const math::WaveSpectrum3D& value) {
    const float highest = kShortestShare * static_cast<float>(size) * 0.5F;
    spectrum = value;
    lengths[0] = std::max(value.getDetailWavelength() * kLongestWaves, kShortestSquare);
    for (std::size_t index = 1; index < kCascades; ++index) {
        lengths[index] = lengths[index - 1] * kLongestWaves / highest;
    }

    seeded = false;
    started = false;
}

WaterDetail3D::Block WaterDetail3D::makeBlock() const {
    const math::WaveSpectrum3D::Options& sea = spectrum->getOptions();
    const math::Vec2 direction = sea.direction.getNormalized();
    Block block;
    block.counts = {size, steps, static_cast<std::int32_t>(sea.seed ^ (sea.seed >> 32U)), 0};
    block.time[1] = math::Math::kTau / static_cast<float>(kPeriod);
    block.time[3] = sea.choppiness;
    block.sea = {spectrum->getScale(), spectrum->getPeakFrequency(), sea.spread, 0.0F};
    block.wind = {direction.x, direction.y, 0.0F, 0.0F};

    float lowest = math::Math::kTau / spectrum->getDetailWavelength();
    for (std::size_t index = 0; index < kCascades; ++index) {
        const float highest = math::Math::kTau * kShortestShare * static_cast<float>(size) * 0.5F / lengths[index];
        block.cascades[index] = {lengths[index], lowest, highest, 0.0F};
        lowest = highest;
    }

    return block;
}

graphics::ComputeProgram::Resource WaterDetail3D::writeBlock(const Block& block) const {
    return kit.getPrograms().writeUniforms(std::as_bytes(std::span(&block, 1)));
}

int WaterDetail3D::getGroups(int texels) const noexcept {
    return (texels * texels * static_cast<int>(kCascades) + WaterKit3D::kWorkgroupSize - 1) / WaterKit3D::kWorkgroupSize;
}

// The waves that the time leaves behind keep a share of their foam, and a time that goes back or a new sea starts without any. The first images have no frame before them, so the water does not move between the two.
void WaterDetail3D::advance(double time, float foamLife) {
    if (started && time == shown) {
        before = current;
        return;
    }

    using Program = WaterKit3D::Program;
    graphics::ComputePrograms& programs = kit.getPrograms();
    const graphics::ComputeProgram::Resource waves{.buffer = values};
    const graphics::ComputeProgram::Resource drawn{.buffer = seeds};
    Block block = makeBlock();
    if (!seeded) {
        programs.dispatch(kit.getProgram(Program::Seed), {{"waterwaves3d_step", writeBlock(block)}, {"waterwaves3d_seeds", drawn}}, getGroups(size));
        seeded = true;
    }

    const bool follows = started && time > shown;
    const double inside = std::fmod(time, kPeriod);
    block.time[0] = static_cast<float>(inside < 0.0 ? inside + kPeriod : inside);
    block.time[2] = follows ? std::exp(static_cast<float>(shown - time) / foamLife) : 0.0F;
    const int next = 1 - current;
    block.counts[3] = next * static_cast<int>(kCascades);

    const graphics::ComputeProgram::Resource uniforms = writeBlock(block);
    programs.dispatch(kit.getProgram(Program::Advance), {{"waterwaves3d_step", uniforms}, {"waterwaves3d_seeds", drawn}, {"waterwaves3d_waves", waves}}, getGroups(size));
    transform(block);
    programs.dispatch(kit.getProgram(Program::Maps), {{"waterwaves3d_step", uniforms}, {"waterwaves3d_waves", waves}, {"waterwaves3d_foam", {.buffer = foam}}, {"wave_displacement", {.texture = displacement}}, {"wave_slope", {.texture = slopes}}}, getGroups(size));

    before = started ? current : next;
    current = next;
    reduce(block, waves);
    shown = time;
    started = true;
}

// A line of texels takes a workgroup of its own, first every row and then every column.
void WaterDetail3D::transform(Block& block) const {
    const graphics::ComputeProgram& program = kit.getProgram(WaterKit3D::Program::Transform);
    for (const std::array<std::int32_t, 4>& strides : {std::array<std::int32_t, 4>{1, size, 0, 0}, std::array<std::int32_t, 4>{size, 1, 0, 0}}) {
        block.strides = strides;
        kit.getPrograms().dispatch(program, {{"waterwaves3d_step", writeBlock(block)}, {"waterwaves3d_waves", {.buffer = values}}}, size * static_cast<int>(kCascades));
    }
}

void WaterDetail3D::reduce(Block& block, const graphics::ComputeProgram::Resource& waves) const {
    const graphics::ComputeProgram& program = kit.getProgram(WaterKit3D::Program::Reduce);
    int from = 0;
    int level = 1;
    for (int side = size / 2; side > 0; side /= 2) {
        const int to = from + side * side * 4 * static_cast<int>(kCascades);
        block.levels = {from, to, side, 0};
        kit.getPrograms().dispatch(program, {{"waterwaves3d_step", writeBlock(block)}, {"waterwaves3d_waves", waves}, {"wave_displacement", {.texture = displacement, .mipLevel = level}}, {"wave_slope", {.texture = slopes, .mipLevel = level}}}, getGroups(side));
        from = to;
        ++level;
    }
}

} // namespace haylen::graphics3d
