#include "3d/graphics/SurfacePipelines3D.hpp"

#include <algorithm>
#include <bit>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/graphics/DeviceSupport3D.hpp"
#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/RecordStream3D.hpp"
#include "3d/graphics/ShadowPlanner3D.hpp"
#include "3d/graphics/SurfaceBits3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/GpuObject.hpp"

namespace haylen::graphics3d {

// The vertex buffers of a mesh and the attributes of a program that read them, and after them the stream of the records of the instances, which steps once for each instance, as the pipeline of a draw of the mesh takes them.
SurfacePipelines3D::VertexInputs SurfacePipelines3D::getVertexInputs(const graphics::Shader& shader, std::string_view program, const Mesh3D& mesh, bool contourNormals) const {
    VertexInputs inputs;
    const std::span<const int> strides = mesh.getStrides();
    for (std::size_t buffer = 0; buffer < strides.size(); ++buffer) {
        inputs.layouts[buffer] = {.stride = strides[buffer]};
    }

    // The normals of a contour take the place of those of its mesh, in the buffer after its own.
    std::size_t records = strides.size();
    if (contourNormals) {
        inputs.layouts[records] = {.stride = Mesh3D::kContourNormalStride};
        inputs.attributes[inputs.attributeCount++] = {.location = shader.findAttribute(shared.device, program, "normal").value(), .buffer = static_cast<int>(records), .offset = 0, .format = Mesh3D::kContourNormalFormat};
        ++records;
    }

    // A shader that takes the feature reads the barycentric coordinates from the buffer of their own, which `bindMesh` binds for every draw of its materials, so a program that reads them takes the feature.
    const std::vector<std::string_view> features = shader.getFeatures();
    const std::optional<int> barycentric = shader.findAttribute(shared.device, program, Material3D::kBarycentricFeature);
    if (std::ranges::find(features, Material3D::kBarycentricFeature) != features.end()) {
        inputs.layouts[records] = {.stride = Mesh3D::kBarycentricStride};
        if (barycentric) {
            inputs.attributes[inputs.attributeCount++] = {.location = *barycentric, .buffer = static_cast<int>(records), .offset = 0, .format = Mesh3D::kBarycentricFormat};
        }

        ++records;
    } else if (barycentric) {
        throw std::invalid_argument(std::format("The shader \"{}\" reads the attribute \"barycentric\" without the feature that binds it. Write \"(barycentric)\" in each of its \"@variants\" lines.", shader.getName()));
    }

    // A raw shader reads the attributes it declares, which the mesh has to give, while a surface reads the second texture coordinates of a mesh without them from its first ones.
    const bool sharesCoordinates = !mesh.has(MeshData3D::Semantic::Uv1) && SurfaceVariants3D::getProgram(shader) == Material3D::kSurfaceProgram;
    for (const auto& [semantic, name] : kInputs) {
        const bool borrowed = semantic == MeshData3D::Semantic::Uv1 && sharesCoordinates;
        const bool replaced = semantic == MeshData3D::Semantic::Normal && contourNormals;
        if (!mesh.has(semantic) && !borrowed && !replaced && shader.findAttribute(shared.device, program, name).has_value()) {
            throw std::invalid_argument(std::format("The shader \"{}\" reads the attribute \"{}\", which the mesh lacks. Read only the attributes that the mesh has, or give the mesh that attribute.", shader.getName(), name));
        }
    }

    for (const Mesh3D::Attribute& attribute : mesh.getAttributes()) {
        const auto input = std::ranges::find(kInputs, attribute.semantic, &std::pair<MeshData3D::Semantic, std::string_view>::first);
        if (input == kInputs.end() || (attribute.semantic == MeshData3D::Semantic::Normal && contourNormals)) {
            continue;
        }

        if (const std::optional<int> location = shader.findAttribute(shared.device, program, input->second)) {
            inputs.attributes[inputs.attributeCount++] = {.location = *location, .buffer = attribute.buffer, .offset = attribute.offset, .format = attribute.format};
        }

        const std::optional<int> second = attribute.semantic == MeshData3D::Semantic::Uv0 && sharesCoordinates ? shader.findAttribute(shared.device, program, "uv1") : std::nullopt;
        if (second) {
            inputs.attributes[inputs.attributeCount++] = {.location = *second, .buffer = attribute.buffer, .offset = attribute.offset, .format = attribute.format};
        }
    }

    const auto recordsBuffer = static_cast<int>(records);
    inputs.bufferCount = records + 1;
    if (shared.deviceSupport.getTier() == Tier3D::Modern) {
        inputs.layouts[records] = {.stride = static_cast<int>(RecordStream3D::kInstanceIndexSize), .perInstance = true};
        if (const std::optional<int> location = shader.findAttribute(shared.device, program, kInstanceIndexInput)) {
            inputs.attributes[inputs.attributeCount++] = {.location = *location, .buffer = recordsBuffer, .offset = 0, .format = gpu::Device::VertexFormat::UInt};
        }

        return inputs;
    }

    const bool shells = std::ranges::find(features, Material3D::kShellsFeature) != features.end();
    inputs.layouts[records] = {.stride = static_cast<int>(shells ? sizeof(RecordStream3D::ShellRecord) : Renderer3D::kInstanceRecordSize), .perInstance = true};
    for (std::size_t row = 0; row < kInstanceInputs.size(); ++row) {
        if (const std::optional<int> location = shader.findAttribute(shared.device, program, kInstanceInputs[row])) {
            inputs.attributes[inputs.attributeCount++] = {.location = *location, .buffer = recordsBuffer, .offset = static_cast<int>(row * 16), .format = gpu::Device::VertexFormat::Float4};
        }
    }

    if (const std::optional<int> location = shader.findAttribute(shared.device, program, kLinksInput)) {
        inputs.attributes[inputs.attributeCount++] = {.location = *location, .buffer = recordsBuffer, .offset = static_cast<int>(kInstanceInputs.size() * 16), .format = gpu::Device::VertexFormat::Float4};
    }

    if (const std::optional<int> location = shader.findAttribute(shared.device, program, kShellInput)) {
        inputs.attributes[inputs.attributeCount++] = {.location = *location, .buffer = recordsBuffer, .offset = static_cast<int>(Renderer3D::kInstanceRecordSize), .format = gpu::Device::VertexFormat::Float};
    }

    return inputs;
}

// The pipelines of the views live with the surface shader, one for each state, set of pipeline bits, count of samples and format, since the bits name the layout of the vertices that the attributes of a mesh give.
gpu::Device::Pipeline SurfacePipelines3D::getMeshPipeline(const graphics::Shader& shader, const MeshState3D& meshState, std::uint64_t bits, const Mesh3D& mesh, const ViewState3D& view) {
    const int samples = view.samples;
    const gpu::Device::PixelFormat format = meshState.alpha == MeshState3D::AlphaDraw::Weighted ? DeviceSupport3D::kSumsFormat : view.format;
    const RenderState3D render = getMeshRender(meshState, bits, view);
    const std::uint64_t key = getMeshKey(meshState, bits, view, render);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); shared.pipelineWaits.serves(found)) {
        return found;
    }

    const std::string name = variants.getVariant(shader, bits & SurfaceBits3D::kMeshVariantBits, meshState.adds ? SurfaceVariants3D::Pass::Additive : SurfaceVariants3D::Pass::View);
    const graphics::Shader::Program& program = shader.getProgram(shared.device, name, (bits & SurfaceBits3D::kStereoBit) != 0 ? gpu::Device::kMultiviewViews : 1);
    const VertexInputs inputs = getVertexInputs(shader, name, mesh, (bits & SurfaceBits3D::kContourNormalsBit) != 0);

    // A blended surface draws premultiplied over what lies behind it, or adds its weighted light and alpha to the sums of weighted transparency. A masked surface with several samples writes its color to the samples that its alpha covers, which the device picks by the alpha, and the alpha of those samples takes it over what they held. The light that a blended surface adds takes the same blending in the second color of a pass that keeps it, so a device without blending of its own for each color draws it too.
    using Factor = gpu::Device::BlendFactor;
    std::array<gpu::Device::ColorTarget, 2> colors{};
    gpu::Device::ColorTarget& color = colors[0];
    color.format = format;
    if (meshState.alpha == MeshState3D::AlphaDraw::Blend) {
        color.blend = getBlend(render);
    } else if (meshState.alpha == MeshState3D::AlphaDraw::Coverage) {
        color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::Zero, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha};
    } else if (meshState.alpha == MeshState3D::AlphaDraw::Weighted) {
        color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::One, .sourceAlpha = Factor::One, .destinationAlpha = Factor::One};
    }

    if (meshState.alpha != MeshState3D::AlphaDraw::Weighted) {
        color.writeMask = render.marks ? gpu::Device::ColorMask::None : getWriteMask(render.colorWrite);
    }

    colors[1] = color;
    using Compare = gpu::Device::CompareFunction;
    gpu::Device::DepthStencil depthStencil = getDepthState(render);
    depthStencil.depthWrite = meshState.writesDepth;
    if (meshState.depthTest == MeshState3D::DepthTest::Always) {
        depthStencil.depthCompare = Compare::Always;
    } else if (meshState.depthTest == MeshState3D::DepthTest::Equal) {
        depthStencil.depthCompare = shared.depth.reversedDepth ? Compare::GreaterEqual : Compare::LessEqual;
    } else if (meshState.depthTest == MeshState3D::DepthTest::Exact) {
        depthStencil.depthCompare = Compare::Equal;
    }

    constexpr std::array<gpu::Device::CullMode, 3> kCullModes{gpu::Device::CullMode::None, gpu::Device::CullMode::Back, gpu::Device::CullMode::Front};
    graphics::GpuObject<gpu::Device::Pipeline> made = shared.device.makePipeline({
        .program = program.program.get(),
        .buffers = std::span(inputs.layouts.data(), inputs.bufferCount),
        .attributes = std::span(inputs.attributes.data(), inputs.attributeCount),
        .indexType = mesh.getIndexType(),
        .colors = std::span(colors.data(), meshState.adds ? 2 : 1),
        .depthStencil = depthStencil,
        .cullMode = kCullModes[static_cast<std::size_t>(meshState.faces)],
        .frontFace = DrawItem3D::getFrontFace(bits),
        .sampleCount = samples,
        .alphaToCoverage = meshState.alpha == MeshState3D::AlphaDraw::Coverage,
        .coarseShading = render.coarse,
        .compileQueue = shared.pipelineWaits.getQueue(),
        .label = "haylen-mesh3d",
    });
    return binder.keepPipeline(shader, key, program, std::move(made));
}

bool SurfacePipelines3D::compilesAhead(core::FunctionRef<gpu::Device::Pipeline()> make) {
    const bool patient = shared.pipelineWaits.getQueue() != nullptr;
    shared.pipelineWaits.setPatient(true);
    const gpu::Device::Pipeline pipeline = make();
    shared.pipelineWaits.setPatient(patient);
    return shared.device.getGpu().getPipelineState(pipeline) == gpu::Device::PipelineState::Compiling;
}

void SurfacePipelines3D::reportRefusal(const graphics::Shader& shader, const MeshState3D& meshState, std::uint64_t bits, gpu::Device::Pipeline pipeline) {
    if (shared.device.getGpu().getPipelineState(pipeline) != gpu::Device::PipelineState::Failed || !refusals.insert(pipeline.id).second) {
        return;
    }

    const std::string name = variants.getVariant(shader, bits & SurfaceBits3D::kMeshVariantBits, meshState.adds ? SurfaceVariants3D::Pass::Additive : SurfaceVariants3D::Pass::View);
    core::Log::error("The graphics driver refused the surface shader \"{}\" in its variant \"{}\", so the surfaces that draw with it are missing from the picture. The error before this one gives the reason of the driver. Materials with fewer features, such as maps, blending or transmission, draw with smaller variants.", shader.getName(), name);
}

bool SurfacePipelines3D::isMeshPipelineReady(const graphics::Shader& shader, const MeshState3D& meshState, std::uint64_t bits, const ViewState3D& view) {
    const gpu::Device::Pipeline found = shader.findPipeline(getMeshKey(meshState, bits, view, getMeshRender(meshState, bits, view)));
    return found.isValid() && shared.device.getGpu().getPipelineState(found) == gpu::Device::PipelineState::Ready;
}

RenderState3D SurfacePipelines3D::getMeshRender(const MeshState3D& meshState, std::uint64_t bits, const ViewState3D& view) {
    RenderState3D render = DrawItem3D::getViewState(view, meshState.render);
    render.coarse = ViewState3D::shadesCoarsely(view, meshState, bits);
    return render;
}

std::uint64_t SurfacePipelines3D::getMeshKey(const MeshState3D& meshState, std::uint64_t bits, const ViewState3D& view, const RenderState3D& render) {
    const gpu::Device::PixelFormat format = meshState.alpha == MeshState3D::AlphaDraw::Weighted ? DeviceSupport3D::kSumsFormat : view.format;
    const std::uint64_t stateBits = static_cast<std::uint64_t>(meshState.faces) | (meshState.writesDepth ? 1ULL << 2U : 0U) | (static_cast<std::uint64_t>(meshState.depthTest) << 3U) | (static_cast<std::uint64_t>(meshState.alpha) << 5U);
    return getStateKey(bits | (static_cast<std::uint64_t>(view.samples) << 21U) | (static_cast<std::uint64_t>(format) << 32U) | (stateBits << 42U) | (meshState.adds ? kAddsKey : 0U), render);
}

// A pipeline of a render state that differs from the default takes a key that the renderer hands out once for each key and state, past every other key of the pipelines of a shader, so the shaders keep their pipelines under keys of one number.
std::uint64_t SurfacePipelines3D::getStateKey(std::uint64_t key, const RenderState3D& render) {
    if (render.isDefault()) {
        return key;
    }

    const auto [found, made] = stateKeys.try_emplace(StateKey{.key = key, .state = render}, kStateKey | stateKeys.size());
    return found->second;
}

std::size_t SurfacePipelines3D::StateKeyHash::operator()(const StateKey& entry) const noexcept {
    const RenderState3D& render = entry.state;
    const Material3D::BlendEquation& equation = render.equation;
    std::uint64_t digest = ViewState3D::fold(entry.key, static_cast<std::uint64_t>(render.blend) | (static_cast<std::uint64_t>(render.depthTest) << 8U) | (static_cast<std::uint64_t>(getWriteMask(render.colorWrite)) << 16U) | (render.stencilDepth ? 1ULL << 24U : 0U) | (render.coarse ? 1ULL << 25U : 0U) | (render.marks ? 1ULL << 26U : 0U));
    digest = ViewState3D::fold(digest, static_cast<std::uint64_t>(equation.colorOperation) | (static_cast<std::uint64_t>(equation.sourceColor) << 8U) | (static_cast<std::uint64_t>(equation.destinationColor) << 16U) | (static_cast<std::uint64_t>(equation.alphaOperation) << 24U) | (static_cast<std::uint64_t>(equation.sourceAlpha) << 32U) | (static_cast<std::uint64_t>(equation.destinationAlpha) << 40U));
    digest = ViewState3D::fold(ViewState3D::fold(digest, std::bit_cast<std::uint32_t>(render.depthBias)), std::bit_cast<std::uint32_t>(render.depthBiasSlope));
    if (render.stencil) {
        const Material3D::Stencil& stencil = *render.stencil;
        digest = ViewState3D::fold(digest, foldStencilFace(stencil.front) | (static_cast<std::uint64_t>(stencil.readMask) << 16U) | (static_cast<std::uint64_t>(stencil.writeMask) << 24U) | (1ULL << 32U));
        digest = stencil.back ? ViewState3D::fold(digest, foldStencilFace(*stencil.back)) : digest;
    }

    return static_cast<std::size_t>(digest);
}

// The test and the operations of a face as one number, of three bits each.
std::uint64_t SurfacePipelines3D::foldStencilFace(const gpu::Device::StencilFace& face) noexcept {
    return static_cast<std::uint64_t>(face.compare) | (static_cast<std::uint64_t>(face.fail) << 3U) | (static_cast<std::uint64_t>(face.depthFail) << 6U) | (static_cast<std::uint64_t>(face.pass) << 9U);
}

// The test of depth of a material compares the nearness that it names, which the reversed depth of a device turns around, and its bias moves the surface toward the camera, which raises a reversed depth and lowers a plain one. Its stencil goes as the material gives it, with the back faces as the front ones unless they have their own.
gpu::Device::DepthStencil SurfacePipelines3D::getDepthState(const RenderState3D& render) const noexcept {
    using Compare = gpu::Device::CompareFunction;
    using Test = Material3D::DepthTest;
    const bool reversed = shared.depth.reversedDepth;
    Compare compare = Compare::Always;
    switch (render.depthTest) {
    case Test::Nearer:
        compare = reversed ? Compare::Greater : Compare::Less;
        break;
    case Test::NearerOrEqual:
        compare = reversed ? Compare::GreaterEqual : Compare::LessEqual;
        break;
    case Test::Equal:
        compare = Compare::Equal;
        break;
    case Test::Farther:
        compare = reversed ? Compare::Less : Compare::Greater;
        break;
    case Test::FartherOrEqual:
        compare = reversed ? Compare::LessEqual : Compare::GreaterEqual;
        break;
    case Test::NotEqual:
        compare = Compare::NotEqual;
        break;
    case Test::Always:
        compare = Compare::Always;
        break;
    case Test::Never:
        compare = Compare::Never;
        break;
    }

    const float toward = reversed ? 1.0F : -1.0F;
    gpu::Device::DepthStencil depthStencil{.format = render.stencilDepth ? shared.deviceSupport.getStencilDepthFormat() : shared.deviceSupport.getDepthFormat(), .depthCompare = compare, .depthBias = render.depthBias * toward, .depthBiasSlope = render.depthBiasSlope * toward};
    if (render.stencil) {
        const Material3D::Stencil& stencil = *render.stencil;
        depthStencil.stencilEnabled = true;
        depthStencil.stencilFront = stencil.front;
        depthStencil.stencilBack = stencil.back.value_or(stencil.front);
        depthStencil.stencilReadMask = stencil.readMask;
        depthStencil.stencilWriteMask = stencil.writeMask;
    }

    return depthStencil;
}

// A blended surface hands the blend its light multiplied by its alpha. Over it keeps what its alpha leaves of what lies behind, added and taken away it leaves the alpha behind as it is, multiplied it scales what lies behind by its color where its alpha covers it, and premultiplied it blends as over, since its light already carries its alpha.
gpu::Device::Blend SurfacePipelines3D::getBlend(const RenderState3D& render) noexcept {
    using Factor = gpu::Device::BlendFactor;
    using Operation = gpu::Device::BlendOperation;
    switch (render.blend) {
    case Material3D::Blend::Normal:
    case Material3D::Blend::Premultiplied:
        break;
    case Material3D::Blend::Additive:
        return {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::One, .sourceAlpha = Factor::Zero, .destinationAlpha = Factor::One};
    case Material3D::Blend::Subtractive:
        return {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::One, .colorOperation = Operation::ReverseSubtract, .sourceAlpha = Factor::Zero, .destinationAlpha = Factor::One};
    case Material3D::Blend::Multiply:
        return {.enabled = true, .sourceColor = Factor::DestinationColor, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::Zero, .destinationAlpha = Factor::One};
    case Material3D::Blend::Custom: {
        const Material3D::BlendEquation& equation = render.equation;
        return {.enabled = true, .sourceColor = equation.sourceColor, .destinationColor = equation.destinationColor, .colorOperation = equation.colorOperation, .sourceAlpha = equation.sourceAlpha, .destinationAlpha = equation.destinationAlpha, .alphaOperation = equation.alphaOperation};
    }
    }

    return {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha};
}

gpu::Device::ColorMask SurfacePipelines3D::getWriteMask(Material3D::ColorWrite write) noexcept {
    using Mask = gpu::Device::ColorMask;
    const unsigned bits = (write.red ? static_cast<unsigned>(Mask::Red) : 0U) | (write.green ? static_cast<unsigned>(Mask::Green) : 0U) | (write.blue ? static_cast<unsigned>(Mask::Blue) : 0U) | (write.alpha ? static_cast<unsigned>(Mask::Alpha) : 0U);
    return static_cast<Mask>(bits);
}

// The pipelines of the G-buffer live with the surface shader, one for each set of surface bits, and draw the folded normal and the roughness with depth, one sample each, and the motion into a second image where the bits ask for it. Those of the depth prepass of a view draw depth alone into the samples and the format of the view, one for each set of surface bits, samples and format.
gpu::Device::Pipeline SurfacePipelines3D::getSurfacePipeline(const graphics::Shader& shader, std::uint64_t bits, const Mesh3D& mesh, const ViewState3D& view, bool prepass, bool adds, const RenderState3D& render) {
    // The depth passes take the test and the bias of the depth of the material and its stencil, so the depth they write is the one that its color pass tests, and none of its blending or channels. The stencil of the view changes only where the color of the surface draws, so the depth that comes first leaves it.
    RenderState3D depthState = DrawItem3D::getViewState(view, {.depthTest = render.depthTest, .depthBias = render.depthBias, .depthBiasSlope = render.depthBiasSlope, .stencil = render.stencil, .marks = render.marks});
    if (prepass && depthState.stencil) {
        depthState.stencil->writeMask = 0;
    }

    const std::uint64_t plain = prepass ? kPrepassKey | bits | (static_cast<std::uint64_t>(view.samples) << 23U) | (static_cast<std::uint64_t>(view.format) << 32U) | (adds ? kAddsKey : 0U) : kSurfaceKey | bits;
    const std::uint64_t key = getStateKey(plain, depthState);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); shared.pipelineWaits.serves(found)) {
        return found;
    }

    const std::string name = variants.getVariant(shader, bits & ~(SurfaceBits3D::kLayoutBits | SurfaceBits3D::kContourNormalsBit), SurfaceVariants3D::Pass::Surfaces);
    const graphics::Shader::Program& program = shader.getProgram(shared.device, name, (bits & SurfaceBits3D::kStereoBit) != 0 ? gpu::Device::kMultiviewViews : 1);
    const VertexInputs inputs = getVertexInputs(shader, name, mesh, (bits & SurfaceBits3D::kContourNormalsBit) != 0);
    std::array<gpu::Device::ColorTarget, 2> colors{{{.format = ViewEffect3D::kNormalsFormat}, {.format = ViewEffect3D::kMotionFormat}}};
    std::size_t count = (bits & SurfaceBits3D::kMotionBit) != 0 ? 2 : 1;
    if (prepass) {
        colors[0] = {.format = view.format, .writeMask = gpu::Device::ColorMask::None};
        colors[1] = colors[0];
        count = adds ? 2 : 1;
    } else if (render.marks) {
        colors[0].writeMask = gpu::Device::ColorMask::None;
        colors[1].writeMask = gpu::Device::ColorMask::None;
    }

    const bool doubleSided = render.marks || ((bits >> 8U) & 1U) != 0;
    gpu::Device::DepthStencil depthStencil = getDepthState(depthState);
    depthStencil.depthWrite = !render.marks;
    graphics::GpuObject<gpu::Device::Pipeline> made = shared.device.makePipeline({
        .program = program.program.get(),
        .buffers = std::span(inputs.layouts.data(), inputs.bufferCount),
        .attributes = std::span(inputs.attributes.data(), inputs.attributeCount),
        .indexType = mesh.getIndexType(),
        .colors = std::span(colors.data(), count),
        .depthStencil = depthStencil,
        .cullMode = doubleSided ? gpu::Device::CullMode::None : gpu::Device::CullMode::Back,
        .frontFace = DrawItem3D::getFrontFace(bits),
        .sampleCount = prepass ? view.samples : 1,
        .compileQueue = shared.pipelineWaits.getQueue(),
        .label = prepass ? "haylen-prepass3d" : "haylen-gbuffer3d",
    });
    return binder.keepPipeline(shader, key, program, std::move(made));
}

// The pipelines of the casters live with the surface shader, one for each set of caster bits, format and count of samples, and draw depth, into the atlas of the shadows or the depth of a render target, with the half floats of the moments for a caster of a variance filter, or the light that a transparent caster lets through into the transmittance map, which multiplies the colors there and keeps the nearest depth in the alpha, without a depth of its own.
gpu::Device::Pipeline SurfacePipelines3D::getCasterPipeline(const graphics::Shader& shader, std::uint64_t bits, const Mesh3D& mesh, gpu::Device::PixelFormat format, int samples, std::string_view label) {
    const std::uint64_t key = kCasterKey | bits | (static_cast<std::uint64_t>(samples) << kCasterSamplesShift) | (static_cast<std::uint64_t>(format) << kCasterFormatShift);
    if (const gpu::Device::Pipeline found = shader.findPipeline(key); shared.pipelineWaits.serves(found)) {
        return found;
    }

    // A surface shader whose caster variants take no bent positions bends its skinned and morphed casters itself, under the same key.
    auto variantBits = static_cast<std::uint32_t>(bits & ~SurfaceBits3D::kMirroredBit);
    const std::vector<std::string_view> declared = shader.getFeatures();
    if (std::ranges::find(declared, SurfaceVariants3D::kPreskinnedFeature) == declared.end()) {
        variantBits &= ~ShadowPlanner3D::kPreskinnedBit;
    }

    const std::string name = variants.getVariant(shader, SurfaceVariants3D::getCasterVariant(variantBits), SurfaceVariants3D::Pass::Caster);
    const graphics::Shader::Program& program = shader.getProgram(shared.device, name, (bits & ShadowPlanner3D::kStereoBit) != 0 ? gpu::Device::kMultiviewViews : 1);
    const VertexInputs inputs = getVertexInputs(shader, name, mesh);
    const bool doubleSided = (bits & ShadowPlanner3D::kDoubleSidedBit) != 0;
    const bool backFaces = (bits & ShadowPlanner3D::kBackFacesBit) != 0;
    const bool moments = (bits & ShadowPlanner3D::kMomentsBit) != 0;
    const bool transmittance = (bits & ShadowPlanner3D::kTransmittanceBit) != 0;
    const bool planar = (bits & ShadowPlanner3D::kPlanarBit) != 0;
    gpu::Device::DepthStencil depthStencil{.format = format, .depthCompare = shared.depth.reversedDepth ? gpu::Device::CompareFunction::Greater : gpu::Device::CompareFunction::Less, .depthWrite = true};
    gpu::Device::ColorTarget color{.format = DeviceSupport3D::kMomentsFormat};
    if (transmittance) {
        const gpu::Device::BlendOperation nearest = shared.depth.reversedDepth ? gpu::Device::BlendOperation::Maximum : gpu::Device::BlendOperation::Minimum;
        depthStencil = {};
        color = {.format = DeviceSupport3D::kTransmittanceFormat, .blend = {.enabled = true, .sourceColor = gpu::Device::BlendFactor::DestinationColor, .destinationColor = gpu::Device::BlendFactor::Zero, .sourceAlpha = gpu::Device::BlendFactor::One, .destinationAlpha = gpu::Device::BlendFactor::One, .alphaOperation = nearest}};
    }

    // A caster flattened onto a plane marks the stencil of the view wherever it lands, whatever lies in front of it, and a flattened face may turn either way.
    if (planar) {
        const gpu::Device::StencilFace marks{.pass = gpu::Device::StencilOperation::IncrementClamp};
        depthStencil = {.format = format, .depthCompare = gpu::Device::CompareFunction::Always, .stencilEnabled = true, .stencilFront = marks, .stencilBack = marks};
    }

    graphics::GpuObject<gpu::Device::Pipeline> made = shared.device.makePipeline({
        .program = program.program.get(),
        .buffers = std::span(inputs.layouts.data(), inputs.bufferCount),
        .attributes = std::span(inputs.attributes.data(), inputs.attributeCount),
        .indexType = mesh.getIndexType(),
        .colors = moments || transmittance ? std::span(&color, 1) : std::span<const gpu::Device::ColorTarget>{},
        .depthStencil = depthStencil,
        .cullMode = doubleSided || planar ? gpu::Device::CullMode::None : (backFaces ? gpu::Device::CullMode::Front : gpu::Device::CullMode::Back),
        .frontFace = DrawItem3D::getFrontFace(bits),
        .sampleCount = samples,
        .compileQueue = shared.pipelineWaits.getQueue(),
        .label = label,
    });
    return binder.keepPipeline(shader, key, program, std::move(made));
}

} // namespace haylen::graphics3d
