#include "3d/graphics/DebugLines3D.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/gpu/SurfaceTurn.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FramePass.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics3d {

void DebugLines3D::begin() noexcept {
    records.clear();
}

std::size_t DebugLines3D::add(std::span<const DebugDraw3D::Line> lines) {
    const std::size_t first = records.size();
    for (const DebugDraw3D::Line& line : lines) {
        records.push_back({
            .from = {line.from.x, line.from.y, line.from.z},
            .to = {line.to.x, line.to.y, line.to.z},
            .color = line.color.toRgba8(),
            .style = {line.style.thickness, line.style.depthTest ? kTestedStyle : kPlainStyle},
        });
    }

    return first;
}

void DebugLines3D::addBand(float nearest, float farthest, math::Color color) {
    records.push_back({.from = {nearest, farthest, 0.0F}, .color = color.toRgba8(), .style = {0.0F, kBandStyle}});
}

void DebugLines3D::upload(graphics::Device& device) {
    if (records.empty()) {
        return;
    }

    if (!buffer.isValid() || capacity < records.size()) {
        capacity = std::max({kInitialCapacity, records.size(), capacity * 2});
        buffer = device.createBuffer(capacity * sizeof(Record), {.usage = {.vertex = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-debug3d-lines", .announcesLoss = false});
    }

    device.writeBuffer(buffer, 0, std::as_bytes(std::span(records)));
}

void DebugLines3D::draw(graphics::Device& device, graphics::Shader& shader, const Edge& edge, std::size_t first, std::size_t count) const {
    if (count == 0 || edge.clip.isEmpty()) {
        return;
    }

    gpu::Device& gpu = device.getGpu();
    gpu.applyViewport(edge.area);
    gpu.applyScissor(edge.clip);
    gpu.applyPipeline(getPipeline(device, shader, edge));

    gpu::Device::Bindings bindings;
    bindings.vertexBuffers[0] = buffer.getGpuBuffer();
    bindings.vertexOffsets[0] = static_cast<int>(first * sizeof(Record));
    if (edge.depth.isValid()) {
        bindings.textures[kDepthSlot] = edge.depth;
        bindings.samplers[kDepthSlot] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    }

    gpu.applyBindings(bindings);

    const gpu::SurfaceTurn::Matrix turned = gpu::SurfaceTurn::turnClip(kIdentity, gpu.getPassTurns());
    const VertexBlock vertex{
        .viewMatrix = edge.viewMatrix.values,
        .projection = edge.projection.values,
        .frame = {edge.area.width, edge.area.height, edge.pixelsPerPoint, 0.0F},
        .turn = {turned[0], turned[1], turned[4], turned[5]},
    };
    // The columns of the turn into the color space of the output fill the rows of the block, which the program reads as the columns of a matrix.
    const std::array<float, 9>& output = edge.toOutput.values;
    const FragmentBlock fragment{
        .settings = {kDepthTolerance, edge.encodes ? 1.0F : 0.0F, static_cast<float>(std::max(edge.layer, 0)), 0.0F},
        .area = {edge.area.x, edge.area.y, edge.area.width, edge.area.height},
        .lines = {edge.lines, edge.parity, 0.0F, 0.0F},
        .reconstruction = edge.reconstruction,
        .toOutput = {{{output[0], output[1], output[2], 0.0F}, {output[3], output[4], output[5], 0.0F}, {output[6], output[7], output[8], 0.0F}}},
    };
    gpu.applyUniforms(kVertexBlock, std::as_bytes(std::span(&vertex, 1)));
    gpu.applyUniforms(kFragmentBlock, std::as_bytes(std::span(&fragment, 1)));
    gpu.draw(0, 6, static_cast<int>(count));
}

// The pipelines live with the shader, one for each kind of destination, format, sample count, the channels that the view writes and whether the lines test the depth of the view or of one eye of two. The swapchain of an opaque window keeps an alpha of 1.
gpu::Device::Pipeline DebugLines3D::getPipeline(graphics::Device& device, graphics::Shader& shader, const Edge& edge) const {
    const graphics::FramePass& pass = edge.pass;
    const bool swapchain = pass.kind == graphics::FramePass::Kind::Swapchain;
    const bool tested = edge.depth.isValid();
    const bool layered = tested && edge.layer >= 0;
    const std::uint64_t key = (swapchain ? 1U : 0U) | (pass.transparent ? 2U : 0U) | (tested ? 4U : 0U) | (layered ? 8U : 0U) | (pass.colorOnly ? 16U : 0U) | (static_cast<std::uint64_t>(pass.color) << 8U) | (static_cast<std::uint64_t>(pass.samples) << 16U) | (static_cast<std::uint64_t>(edge.channels) << 32U);
    if (const gpu::Device::Pipeline kept = shader.findPipeline(key); kept.isValid()) {
        return kept;
    }

    std::string name = "debug3d";
    if (tested) {
        constexpr std::array<std::string_view, 2> kTested{"tested", "layer"};
        const std::span<const std::string_view> features = std::span(kTested).first(layered ? 2U : 1U);
        const std::optional<std::string> variant = shader.findVariant("debug3d", features);
        if (!variant) {
            throw std::logic_error("The shader package \"debug3d\" holds no variant of the lines that test the depth of a view.");
        }

        name = *variant;
    }

    using Factor = gpu::Device::BlendFactor;
    const gpu::Device::ColorMask written = swapchain && !pass.transparent ? gpu::Device::ColorMask::Rgb : gpu::Device::ColorMask::All;
    const auto channels = static_cast<gpu::Device::ColorMask>(static_cast<std::uint8_t>(written) & static_cast<std::uint8_t>(edge.channels));
    const gpu::Device::ColorTarget color{
        .format = pass.color,
        .writeMask = channels,
        .blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha},
    };
    const gpu::Device::VertexBufferLayout layout{.stride = static_cast<int>(sizeof(Record)), .perInstance = true};
    std::array<gpu::Device::VertexAttribute, 4> attributes{};
    std::size_t attributeCount = 0;
    // clang-format off
    const auto add = [&](std::string_view input, int offset, gpu::Device::VertexFormat format) {
        if (const std::optional<int> location = shader.findAttribute(device, name, input)) {
            attributes[attributeCount] = {.location = *location, .offset = offset, .format = format};
            ++attributeCount;
        }
    };
    // clang-format on
    add("line_from", static_cast<int>(offsetof(Record, from)), gpu::Device::VertexFormat::Float3);
    add("line_to", static_cast<int>(offsetof(Record, to)), gpu::Device::VertexFormat::Float3);
    add("line_color", static_cast<int>(offsetof(Record, color)), gpu::Device::VertexFormat::UByte4Normalized);
    add("line_style", static_cast<int>(offsetof(Record, style)), gpu::Device::VertexFormat::Float2);

    const graphics::Shader::Program& program = shader.getProgram(device, name);
    graphics::GpuObject<gpu::Device::Pipeline> made = device.makePipeline({
        .program = program.program.get(),
        .buffers = std::span(&layout, 1),
        .attributes = std::span(attributes.data(), attributeCount),
        .colors = std::span(&color, 1),
        .sampleCount = pass.samples,
        .swapchain = swapchain,
        .colorOnly = pass.colorOnly,
        .label = "haylen-debug3d-lines",
    });
    return shader.keepPipeline(key, std::move(made));
}

} // namespace haylen::graphics3d
