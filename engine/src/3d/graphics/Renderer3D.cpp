#include "haylen/3d/graphics/Renderer3D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/debug/Counters.hpp"
#include "haylen/gpu/SurfaceTurn.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/FramePass.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Frustum.hpp"

namespace haylen::graphics3d {

// What the renderer keeps between frames and what one frame recorded.
struct Renderer3D::State {
    // The queues of a view, drawn in this order: opaque surfaces, masked surfaces and blended surfaces.
    enum class Queue : std::uint8_t {
        Opaque,
        Mask,
        Blend,
    };

    // A submesh of an instance that a view draws, with the key it sorts by.
    struct Draw {
        std::uint64_t key = 0;
        std::uint32_t place = 0;
        std::uint32_t submesh = 0;
    };

    // The uniform buffer that holds the data of every instance of a world, one block at each place of the world, and whether a view of the frame draws the world.
    struct WorldBuffer {
        std::weak_ptr<RenderWorld3D> world;
        graphics::Buffer buffer;
        std::size_t capacity = 0;
        bool drawn = false;
    };

    // A view of the frame, whose slot keeps its image and its list of draws for the views of later frames.
    struct View {
        std::shared_ptr<RenderWorld3D> world;
        Camera3D camera;
        std::size_t buffer = 0;
        math::Rect area;
        math::Rect scissor;
        int width = 1;
        int height = 1;
        math::Mat4 viewProjection;
        float exposure = 1.0F;
        graphics::RenderTarget target;
        std::vector<Draw> draws;
        std::size_t instances = 0;
        std::size_t culled = 0;
    };

    // The view block of the mesh program, the material block of its fragment stage and the block of an instance, laid out under the std140 rules.
    struct ViewBlock {
        std::array<float, 16> viewProjection{};
        std::array<float, 4> settings{};
    };

    struct MaterialBlock {
        std::array<float, 4> baseColor{};
        std::array<float, 4> settings{};
    };

    struct InstanceBlock {
        std::array<float, 16> model{};
        std::array<float, 4> tint{};
    };

    // The blocks of the output program: the settings of its fragment stage and the turn of the pass in clip space of its vertex stage.
    struct OutputBlock {
        std::array<float, 4> settings{};
    };

    struct TurnBlock {
        std::array<float, 4> turn{};
    };

    static_assert(sizeof(InstanceBlock) == kInstanceBlockSize);

    // The slots of the uniform blocks of the mesh program and of the output program.
    static constexpr int kViewBlock = 0;
    static constexpr int kInstanceBlock = 1;
    static constexpr int kMaterialBlock = 2;
    static constexpr int kOutputBlock = 0;
    static constexpr int kTurnBlock = 1;

    // The programs of the mesh program, by the bits of its variants: a base color texture, colors of the vertices and an alpha mask.
    static constexpr std::uint32_t kTextureBit = 1;
    static constexpr std::uint32_t kColorBit = 2;
    static constexpr std::uint32_t kMaskBit = 4;
    static constexpr std::array<std::string_view, 8> kMeshPrograms{"mesh3d", "mesh3d_uv", "mesh3d_color", "mesh3d_uv_color", "mesh3d_mask", "mesh3d_uv_mask", "mesh3d_color_mask", "mesh3d_uv_color_mask"};

    // The vertex inputs of the mesh program, by the attributes of meshes they read.
    static constexpr std::array<std::pair<MeshData3D::Semantic, std::string_view>, 3> kInputs{{{MeshData3D::Semantic::Position, "position"}, {MeshData3D::Semantic::Uv0, "uv0"}, {MeshData3D::Semantic::Color, "color"}}};

    // The world buffers start with room for this many instances and double when a world outgrows them.
    static constexpr std::size_t kInitialCapacity = 64;

    static constexpr gpu::SurfaceTurn::Matrix kIdentity{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F};

    State(graphics::Device& graphics, core::JobSystem& workers, graphics::FrameComposer& frames);

    [[nodiscard]] static Queue getQueue(const Material3D& material) noexcept;

    // The bits that pick the pipeline of a submesh: the variant of the program, whether back faces draw, how the mesh lays out its vertices, which attributes it has and the size of its indices.
    [[nodiscard]] static std::uint32_t getPipelineBits(const Mesh3D& mesh, const Material3D& material) noexcept;
    [[nodiscard]] static std::uint64_t makeKey(Queue queue, std::uint32_t pipeline, const Mesh3D& mesh, const Material3D& material, float distance) noexcept;
    [[nodiscard]] static std::uint32_t getOrderedBits(float distance) noexcept;
    [[nodiscard]] static const Material3D& getMaterial(const std::vector<Material3D>& materials, std::uint32_t slot) noexcept;
    [[nodiscard]] static math::Rect placePart(const math::Rect& part, const math::Rect& destination) noexcept;

    void loadShaders();
    [[nodiscard]] math::Rect getDestination(std::size_t destination) const;
    void claimBuffer(View& view);
    void prepareTarget(View& view);
    void cull(View& view) const;
    void writeInstances(WorldBuffer& buffer, RenderWorld3D& world);
    void writeAllInstances(WorldBuffer& buffer, const RenderWorld3D& world);
    void drawView(const View& view);
    [[nodiscard]] gpu::Device::Pipeline getMeshPipeline(Queue queue, std::uint32_t bits, const Mesh3D& mesh);
    [[nodiscard]] gpu::Device::Pipeline getOutputPipeline(const graphics::FramePass& pass, bool over);

    graphics::Device& device;
    core::JobSystem& jobs;
    graphics::FrameComposer& composer;
    DepthConvention3D depth;
    gpu::Device::PixelFormat colorFormat = gpu::Device::PixelFormat::Rgba8Srgb;
    gpu::Device::PixelFormat depthFormat = gpu::Device::PixelFormat::Depth32Float;

    std::optional<graphics::Shader> meshShader;
    std::optional<graphics::Shader> outputShader;
    std::vector<View> views;
    std::size_t viewCount = 0;
    std::vector<WorldBuffer> buffers;
    std::vector<std::byte> staging;
    bool drawing = false;
    Stats stats;
};

Renderer3D::State::State(graphics::Device& graphics, core::JobSystem& workers, graphics::FrameComposer& frames) : device(graphics), jobs(workers), composer(frames) {
    const gpu::Device::Capabilities& capabilities = device.getGpu().getCapabilities();
    depth = DepthConvention3D::of(capabilities);

    const gpu::Device::FormatSupport& half = capabilities.getFormat(gpu::Device::PixelFormat::Rgba16Float);
    if (half.render && half.blend && half.filter) {
        colorFormat = gpu::Device::PixelFormat::Rgba16Float;
    }

    if (!capabilities.getFormat(gpu::Device::PixelFormat::Depth32Float).render) {
        depthFormat = gpu::Device::PixelFormat::Depth24Stencil8;
    }
}

Renderer3D::State::Queue Renderer3D::State::getQueue(const Material3D& material) noexcept {
    switch (material.getOptions().alphaMode) {
    case Material3D::AlphaMode::Opaque:
        return Queue::Opaque;
    case Material3D::AlphaMode::Mask:
        return Queue::Mask;
    case Material3D::AlphaMode::Blend:
        break;
    }

    return Queue::Blend;
}

// A base color texture reaches the program only from a mesh with texture coordinates.
std::uint32_t Renderer3D::State::getPipelineBits(const Mesh3D& mesh, const Material3D& material) noexcept {
    const Material3D::Options& options = material.getOptions();
    std::uint32_t variant = 0;
    if (options.baseColorTexture.isValid() && mesh.has(MeshData3D::Semantic::Uv0)) {
        variant |= kTextureBit;
    }

    if (mesh.has(MeshData3D::Semantic::Color)) {
        variant |= kColorBit;
    }

    if (options.alphaMode == Material3D::AlphaMode::Mask) {
        variant |= kMaskBit;
    }

    std::uint32_t attributes = 0;
    for (std::size_t index = 0; index < Mesh3D::kAttributes.size(); ++index) {
        if (mesh.has(Mesh3D::kAttributes[index])) {
            attributes |= 1U << index;
        }
    }

    const std::uint32_t sided = options.doubleSided ? 1U : 0U;
    const std::uint32_t layout = mesh.getLayout() == Mesh3D::Layout::SeparatePositions ? 1U : 0U;
    const std::uint32_t wide = mesh.getIndexType() == gpu::Device::IndexType::UInt32 ? 1U : 0U;
    return variant | (sided << 3U) | (layout << 4U) | (attributes << 5U) | (wide << 11U);
}

// Opaque and masked surfaces sort by pipeline, material and mesh, so the draws change state as seldom as they can, and then from front to back in coarse steps of distance, so near surfaces hide the work of far ones. Blended surfaces sort from back to front first, since each draws over what lies behind it.
std::uint64_t Renderer3D::State::makeKey(Queue queue, std::uint32_t pipeline, const Mesh3D& mesh, const Material3D& material, float distance) noexcept {
    const auto queueBits = static_cast<std::uint64_t>(queue) << 62U;
    const std::uint64_t distanceBits = getOrderedBits(distance);
    if (queue == Queue::Blend) {
        return queueBits | ((0xFFFFFFFFULL - distanceBits) << 30U) | (static_cast<std::uint64_t>(pipeline & 0xFFFU) << 18U) | (material.getId() & 0x3FFFFU);
    }

    return queueBits | (static_cast<std::uint64_t>(pipeline & 0xFFFU) << 50U) | (static_cast<std::uint64_t>(material.getId() & 0xFFFFFU) << 30U) | (static_cast<std::uint64_t>(mesh.getId() & 0xFFFFU) << 14U) | (distanceBits >> 18U);
}

// The bits of a float that is not negative grow with its value, so they order distances as integers do.
std::uint32_t Renderer3D::State::getOrderedBits(float distance) noexcept {
    return std::bit_cast<std::uint32_t>(std::isfinite(distance) ? std::max(distance, 0.0F) : 0.0F);
}

// The submesh slots past the list of materials take its last material.
const Material3D& Renderer3D::State::getMaterial(const std::vector<Material3D>& materials, std::uint32_t slot) noexcept {
    return materials[std::min<std::size_t>(slot, materials.size() - 1)];
}

math::Rect Renderer3D::State::placePart(const math::Rect& part, const math::Rect& destination) noexcept {
    return {destination.x + part.x * destination.width, destination.y + part.y * destination.height, part.width * destination.width, part.height * destination.height};
}

// The programs are made the first time a view needs them, and their stages start compiling on the I/O pool where the device compiles a program when it is made.
void Renderer3D::State::loadShaders() {
    if (meshShader) {
        return;
    }

    meshShader = graphics::Shader::parse(core::EmbeddedFiles::getMesh3DShader());
    outputShader = graphics::Shader::parse(core::EmbeddedFiles::getOutput3DShader());
    meshShader->prepare(device, jobs);
    outputShader->prepare(device, jobs);
}

// The screen covers the visible area of the frame, and a capture its whole image.
math::Rect Renderer3D::State::getDestination(std::size_t destination) const {
    if (destination == 0) {
        return composer.getViewport().getPixelRect();
    }

    const math::Vec2 size = composer.getCaptureTarget(destination).getSize();
    return {0.0F, 0.0F, size.x, size.y};
}

// A world takes the buffer it had in earlier frames, or a new one.
void Renderer3D::State::claimBuffer(View& view) {
    for (std::size_t index = 0; index < buffers.size(); ++index) {
        WorldBuffer& candidate = buffers[index];
        if (!candidate.world.owner_before(view.world) && !view.world.owner_before(candidate.world)) {
            candidate.drawn = true;
            view.buffer = index;
            return;
        }
    }

    view.buffer = buffers.size();
    buffers.push_back({.world = view.world, .buffer = {}, .capacity = 0, .drawn = true});
}

// The image of a view keeps its size and format while the view does, so a frame that draws what the frame before drew makes nothing.
void Renderer3D::State::prepareTarget(View& view) {
    if (view.target.isValid() && view.target.getWidth() == view.width && view.target.getHeight() == view.height) {
        return;
    }

    view.target = device.createRenderTarget(view.width, view.height, {.filter = graphics::Texture::Filter::Nearest}, {.colors = {colorFormat}, .depthFormat = depthFormat});
}

// Skips the hidden instances and those outside the frustum of the camera, then lists a draw for every submesh of the others and sorts them.
void Renderer3D::State::cull(View& view) const {
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const math::Frustum frustum = math::Frustum::fromMatrix(view.viewProjection, depth.depthRange);
    const math::Vec3 eye = view.camera.position;
    const math::Vec3 forward = view.camera.getForward();
    view.draws.clear();
    view.instances = 0;
    view.culled = 0;

    for (std::uint32_t place = 0; place < instances.meshes.size(); ++place) {
        if (instances.visible[place] == 0 || (instances.layers[place] & view.camera.layers) == 0) {
            continue;
        }

        const math::Sphere& bounds = instances.bounds[place];
        if (frustum.classify(bounds) == math::Frustum::Containment::Outside) {
            ++view.culled;
            continue;
        }

        ++view.instances;
        const Mesh3D& mesh = instances.meshes[place];
        const std::vector<Material3D>& materials = instances.materials[place];
        const float distance = math::Vec3::dot(bounds.center - eye, forward);
        const std::span<const MeshData3D::Submesh> submeshes = mesh.getSubmeshes();
        for (std::uint32_t submesh = 0; submesh < submeshes.size(); ++submesh) {
            const Material3D& material = getMaterial(materials, submeshes[submesh].material);
            const std::uint64_t key = makeKey(getQueue(material), getPipelineBits(mesh, material), mesh, material, distance);
            view.draws.push_back({.key = key, .place = place, .submesh = submesh});
        }
    }

    // clang-format off
    std::ranges::sort(view.draws, [](const Draw& lhs, const Draw& rhs) {
        return lhs.key != rhs.key ? lhs.key < rhs.key : (lhs.place != rhs.place ? lhs.place < rhs.place : lhs.submesh < rhs.submesh);
    });
    // clang-format on
}

// A buffer without room for the world, or new to it, takes the data of every instance, and the others take the instances that changed.
void Renderer3D::State::writeInstances(WorldBuffer& buffer, RenderWorld3D& world) {
    if (!buffer.buffer.isValid() || buffer.capacity < world.size()) {
        buffer.capacity = std::max({kInitialCapacity, world.size(), buffer.capacity * 2});
        buffer.buffer = device.createBuffer(buffer.capacity * gpu::Device::kUniformBufferAlignment, {.usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-instances3d"});
        writeAllInstances(buffer, world);
        world.clearChanged();
        return;
    }

    const RenderWorld3D::Instances instances = world.getInstances();
    for (const std::uint32_t place : world.getChanged()) {
        if (place >= world.size()) {
            continue;
        }

        InstanceBlock block{.model = instances.transforms[place].values};
        const math::Color tint = instances.tints[place].getLinear();
        block.tint = {tint.r, tint.g, tint.b, tint.a};
        device.writeBuffer(buffer.buffer, place * gpu::Device::kUniformBufferAlignment, std::as_bytes(std::span(&block, 1)));
        stats.uploadedBytes += sizeof(InstanceBlock);
    }

    world.clearChanged();
}

void Renderer3D::State::writeAllInstances(WorldBuffer& buffer, const RenderWorld3D& world) {
    if (world.size() == 0) {
        return;
    }

    const RenderWorld3D::Instances instances = world.getInstances();
    const std::size_t bytes = (world.size() - 1) * gpu::Device::kUniformBufferAlignment + sizeof(InstanceBlock);
    staging.resize(std::max(staging.size(), bytes));
    for (std::size_t place = 0; place < world.size(); ++place) {
        InstanceBlock block{.model = instances.transforms[place].values};
        const math::Color tint = instances.tints[place].getLinear();
        block.tint = {tint.r, tint.g, tint.b, tint.a};
        std::memcpy(staging.data() + place * gpu::Device::kUniformBufferAlignment, &block, sizeof(block));
    }

    device.writeBuffer(buffer.buffer, 0, std::span(staging.data(), bytes));
    stats.uploadedBytes += bytes;
}

// Draws the sorted draws of a view into its image, applying a pipeline, the bindings and the material block only when they change.
void Renderer3D::State::drawView(const View& view) {
    gpu::Device& gpu = device.getGpu();
    const Camera3D::Clear clear = view.camera.clear;
    const math::Color background = clear == Camera3D::Clear::Color ? view.camera.clearColor.getLinear().getPremultiplied() : math::Color::transparent();
    const gpu::Device::ColorAttachment color{.image = view.target.getColorAttachment(0), .load = clear == Camera3D::Clear::None ? gpu::Device::Load::Keep : gpu::Device::Load::Clear, .clear = background};
    const gpu::Device::DepthStencilAttachment depthAttachment{
        .image = view.target.getDepthAttachment(),
        .depthLoad = clear == Camera3D::Clear::None ? gpu::Device::Load::Keep : gpu::Device::Load::Clear,
        .depthStore = clear == Camera3D::Clear::None ? gpu::Device::Store::Store : gpu::Device::Store::Discard,
        .clearDepth = depth.reversedDepth ? 0.0F : 1.0F,
    };
    composer.beginPass({.colors = std::span(&color, 1), .depthStencil = depthAttachment, .label = "haylen-view3d-pass"});
    ++stats.passes;

    const math::Rect pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);

    const ViewBlock viewBlock{.viewProjection = view.viewProjection.values, .settings = {view.exposure, 0.0F, 0.0F, 0.0F}};
    const gpu::Device::Buffer instanceBuffer = buffers[view.buffer].buffer.getGpuBuffer();
    const RenderWorld3D::Instances instances = view.world->getInstances();
    gpu::Device::Pipeline applied{};
    gpu::Device::Bindings bound{};
    const Material3D* written = nullptr;
    std::uint32_t writtenVersion = 0;

    for (const Draw& draw : view.draws) {
        const Mesh3D& mesh = instances.meshes[draw.place];
        const MeshData3D::Submesh& submesh = mesh.getSubmeshes()[draw.submesh];
        const Material3D& material = getMaterial(instances.materials[draw.place], submesh.material);
        const Queue queue = getQueue(material);
        const std::uint32_t bits = getPipelineBits(mesh, material);

        std::uint32_t first = submesh.firstIndex;
        std::uint32_t end = submesh.firstIndex + submesh.indexCount;
        if (const std::optional<Mesh3D::DrawRange>& range = mesh.getDrawRange()) {
            first = std::max(first, range->firstIndex);
            end = std::min(end, range->firstIndex + range->indexCount);
        }

        if (end <= first) {
            continue;
        }

        // The blocks of the view and of the material go again with every pipeline, since a pipeline of another program loses them.
        const gpu::Device::Pipeline pipeline = getMeshPipeline(queue, bits, mesh);
        if (pipeline != applied) {
            gpu.applyPipeline(pipeline);
            gpu.applyUniforms(kViewBlock, std::as_bytes(std::span(&viewBlock, 1)));
            applied = pipeline;
            written = nullptr;
            ++stats.pipelineChanges;
        }

        gpu::Device::Bindings bindings;
        const std::span<const graphics::Buffer> vertexBuffers = mesh.getVertexBuffers();
        for (std::size_t buffer = 0; buffer < vertexBuffers.size(); ++buffer) {
            bindings.vertexBuffers[buffer] = vertexBuffers[buffer].getGpuBuffer();
        }

        bindings.indexBuffer = mesh.getIndexBuffer().getGpuBuffer();
        bindings.uniformBuffers[kInstanceBlock] = {.buffer = instanceBuffer, .offset = draw.place * gpu::Device::kUniformBufferAlignment};
        const Material3D::Options& options = material.getOptions();
        const bool textured = (bits & kTextureBit) != 0;
        if (textured) {
            bindings.textures[0] = options.baseColorTexture.getResource()->getImage();
            bindings.samplers[0] = device.getSampler(options.baseColorTexture.getOptions());
        }

        if (bindings != bound) {
            gpu.applyBindings(bindings);
            bound = bindings;
        }

        if (written != &material || writtenVersion != material.getVersion()) {
            const math::Color base = options.baseColor.getLinear();
            const bool encoded = textured && options.baseColorTexture.getFormat() == gpu::Device::PixelFormat::Rgba8;
            const MaterialBlock block{.baseColor = {base.r, base.g, base.b, base.a}, .settings = {options.alphaCutoff, encoded ? 1.0F : 0.0F, queue == Queue::Blend ? 1.0F : 0.0F, 0.0F}};
            gpu.applyUniforms(kMaterialBlock, std::as_bytes(std::span(&block, 1)));
            written = &material;
            writtenVersion = material.getVersion();
        }

        gpu.draw(static_cast<int>(first), static_cast<int>(end - first), 1);
        ++stats.drawCalls;
    }

    composer.endPass();
}

// The pipelines of the meshes live with the mesh program, one for each queue and each set of pipeline bits, since the bits name the layout of the vertices that the attributes of a mesh give.
gpu::Device::Pipeline Renderer3D::State::getMeshPipeline(Queue queue, std::uint32_t bits, const Mesh3D& mesh) {
    const std::uint64_t key = bits | (static_cast<std::uint64_t>(queue) << 12U);
    if (const gpu::Device::Pipeline found = meshShader->findPipeline(key); found.isValid()) {
        return found;
    }

    const std::string_view name = kMeshPrograms[bits & 7U];
    const graphics::Shader::Program& program = meshShader->getProgram(device, name);

    std::array<gpu::Device::VertexBufferLayout, gpu::Device::kMaxVertexBuffers> layouts{};
    const std::span<const int> strides = mesh.getStrides();
    for (std::size_t buffer = 0; buffer < strides.size(); ++buffer) {
        layouts[buffer] = {.stride = strides[buffer]};
    }

    std::array<gpu::Device::VertexAttribute, kInputs.size()> attributes{};
    std::size_t count = 0;
    for (const Mesh3D::Attribute& attribute : mesh.getAttributes()) {
        const auto input = std::ranges::find(kInputs, attribute.semantic, &std::pair<MeshData3D::Semantic, std::string_view>::first);
        if (input == kInputs.end()) {
            continue;
        }

        if (const std::optional<int> location = meshShader->findAttribute(name, input->second)) {
            attributes[count++] = {.location = *location, .buffer = attribute.buffer, .offset = attribute.offset, .format = attribute.format};
        }
    }

    using Factor = gpu::Device::BlendFactor;
    gpu::Device::ColorTarget color{.format = colorFormat};
    if (queue == Queue::Blend) {
        color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha};
    }

    const bool doubleSided = ((bits >> 3U) & 1U) != 0;
    const gpu::Device::DepthStencil depthStencil{.format = depthFormat, .depthCompare = depth.reversedDepth ? gpu::Device::CompareFunction::Greater : gpu::Device::CompareFunction::Less, .depthWrite = queue != Queue::Blend};
    graphics::GpuObject<gpu::Device::Pipeline> made = device.own(device.getGpu().makePipeline({
        .program = program.program.get(),
        .buffers = std::span(layouts.data(), strides.size()),
        .attributes = std::span(attributes.data(), count),
        .indexType = mesh.getIndexType(),
        .colors = std::span(&color, 1),
        .depthStencil = depthStencil,
        .cullMode = doubleSided ? gpu::Device::CullMode::None : gpu::Device::CullMode::Back,
        .frontFace = gpu::Device::FrontFace::CounterClockwise,
        .label = "haylen-mesh3d",
    }));
    return meshShader->keepPipeline(key, std::move(made));
}

// The pipelines of the output live with the output program, one for each kind of destination, format, sample count and blend. The swapchain of an opaque window keeps an alpha of 1.
gpu::Device::Pipeline Renderer3D::State::getOutputPipeline(const graphics::FramePass& pass, bool over) {
    const bool swapchain = pass.kind == graphics::FramePass::Kind::Swapchain;
    const std::uint64_t key = (swapchain ? 1U : 0U) | (pass.transparent ? 2U : 0U) | (over ? 4U : 0U) | (static_cast<std::uint64_t>(pass.color) << 8U) | (static_cast<std::uint64_t>(pass.samples) << 16U);
    if (const gpu::Device::Pipeline found = outputShader->findPipeline(key); found.isValid()) {
        return found;
    }

    using Factor = gpu::Device::BlendFactor;
    gpu::Device::ColorTarget color{.format = pass.color, .writeMask = swapchain && !pass.transparent ? gpu::Device::ColorMask::Rgb : gpu::Device::ColorMask::All};
    if (over) {
        color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha};
    }

    const graphics::Shader::Program& program = outputShader->getProgram(device, "output3d");
    graphics::GpuObject<gpu::Device::Pipeline> made = device.own(device.getGpu().makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .sampleCount = pass.samples, .swapchain = swapchain, .label = "haylen-output3d"}));
    return outputShader->keepPipeline(key, std::move(made));
}

Renderer3D::Renderer3D(graphics::Device& device, core::JobSystem& jobs, graphics::FrameComposer& composer) : state(std::make_unique<State>(device, jobs, composer)) {}

Renderer3D::~Renderer3D() = default;

// The view takes everything from its camera before it joins the frame, so a camera that cannot draw leaves no entry behind.
void Renderer3D::render(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, const ViewOptions& options) {
    State& current = *state;
    if (!current.drawing) {
        throw std::logic_error("A 3D view draws only while the frame draws, such as in the render hook of a scene.");
    }

    if (!world) {
        throw std::invalid_argument("A 3D view needs a render world to draw.");
    }

    const math::Rect destination = current.getDestination(current.composer.getCurrentDestination());
    const math::Rect area = camera.getViewArea(destination);
    if (camera.scissor) {
        Camera3D::checkPart(*camera.scissor);
    }

    const int width = std::max(1, static_cast<int>(std::lround(area.width)));
    const int height = std::max(1, static_cast<int>(std::lround(area.height)));
    const math::Mat4 projection = camera.getProjectionMatrix({static_cast<float>(width), static_cast<float>(height)}, current.depth.depthRange, current.depth.reversedDepth);
    const float exposure = camera.getAppliedExposure();
    current.loadShaders();

    if (current.viewCount == current.views.size()) {
        current.views.emplace_back();
    }

    const std::size_t index = current.viewCount;
    State::View& view = current.views[index];
    view.world = std::move(world);
    view.camera = camera;
    view.area = area;
    view.scissor = camera.scissor ? State::placePart(*camera.scissor, destination) : area;
    view.width = width;
    view.height = height;
    view.viewProjection = projection * camera.getViewMatrix();
    view.exposure = exposure;
    current.composer.addEntry(*this, index, options.order);
    ++current.viewCount;
    ++current.stats.views;
}

void Renderer3D::render(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera) {
    render(std::move(world), camera, ViewOptions{});
}

const DepthConvention3D& Renderer3D::getDepthConvention() const noexcept {
    return state->depth;
}

gpu::Device::PixelFormat Renderer3D::getColorFormat() const noexcept {
    return state->colorFormat;
}

gpu::Device::PixelFormat Renderer3D::getDepthFormat() const noexcept {
    return state->depthFormat;
}

const Renderer3D::Stats& Renderer3D::getStats() const noexcept {
    return state->stats;
}

void Renderer3D::reportStats(debug::Counters& counters) const {
    const Stats& stats = state->stats;
    counters.add("views3D", "3D views", stats.views);
    counters.add("passes", "Passes", stats.passes);
    counters.add("drawCalls", "Draw calls", stats.drawCalls);
    counters.add("instances3D", "3D instances", stats.instances);
    counters.add("culled3D", "3D instances culled", stats.culled);
    counters.add("pipelineChanges3D", "3D pipeline changes", stats.pipelineChanges);
    counters.add("uploadedBytes", "Uploaded bytes", stats.uploadedBytes);
}

void Renderer3D::beginFrame(graphics::FrameComposer&) {
    state->drawing = true;
    state->stats = {};
}

void Renderer3D::closeEntry() {}

// The images of the views and the buffers of their worlds are claimed on the frame thread, and the views cull and sort their draws in parallel, since each one writes only its own list.
void Renderer3D::prepare(graphics::FrameComposer&) {
    State& current = *state;
    current.drawing = false;
    for (std::size_t index = 0; index < current.viewCount; ++index) {
        State::View& view = current.views[index];
        current.claimBuffer(view);
        current.prepareTarget(view);
    }

    // clang-format off
    current.jobs.parallelFor(0, current.viewCount, 1, [&current](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            current.cull(current.views[index]);
        }
    });
    // clang-format on

    for (std::size_t index = 0; index < current.viewCount; ++index) {
        current.stats.instances += current.views[index].instances;
        current.stats.culled += current.views[index].culled;
    }
}

void Renderer3D::upload(graphics::FrameComposer&) {
    State& current = *state;
    for (State::WorldBuffer& buffer : current.buffers) {
        if (!buffer.drawn) {
            continue;
        }

        const std::shared_ptr<RenderWorld3D> world = buffer.world.lock();
        current.writeInstances(buffer, *world);
    }
}

bool Renderer3D::readsScreen() const {
    return false;
}

void Renderer3D::renderOffscreen(graphics::FrameComposer&, std::size_t entry) {
    state->drawView(state->views[entry]);
}

// The image of the view covers its area of the destination, inside its scissor, replacing what lies there when the view clears to its color and over it otherwise.
void Renderer3D::composite(graphics::FrameComposer&, std::size_t entry, const graphics::FramePass& pass) {
    State& current = *state;
    const State::View& view = current.views[entry];
    const math::Rect clip = view.scissor.intersection(pass.bounds);
    if (clip.isEmpty()) {
        return;
    }

    gpu::Device& gpu = current.device.getGpu();
    gpu.applyViewport(view.area);
    gpu.applyScissor(clip);
    gpu.applyPipeline(current.getOutputPipeline(pass, view.camera.clear != Camera3D::Clear::Color));

    gpu::Device::Bindings bindings;
    bindings.textures[0] = view.target.getTexture().getResource()->getImage();
    bindings.samplers[0] = current.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu.applyBindings(bindings);

    const gpu::SurfaceTurn::Matrix turned = gpu::SurfaceTurn::turnClip(State::kIdentity, gpu.getPassTurns());
    const State::TurnBlock turn{.turn = {turned[0], turned[1], turned[4], turned[5]}};
    const State::OutputBlock output{.settings = {gpu.getCapabilities().originTopLeft ? 0.0F : 1.0F, 0.0F, 0.0F, 0.0F}};
    gpu.applyUniforms(State::kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.applyUniforms(State::kOutputBlock, std::as_bytes(std::span(&output, 1)));
    gpu.draw(0, 3, 1);
    ++current.stats.drawCalls;
}

// The views let go of their worlds, and the buffers of worlds that no longer exist go back to the device.
void Renderer3D::endFrame() noexcept {
    State& current = *state;
    current.drawing = false;
    for (std::size_t index = 0; index < current.viewCount; ++index) {
        current.views[index].world.reset();
    }

    current.viewCount = 0;
    for (State::WorldBuffer& buffer : current.buffers) {
        buffer.drawn = false;
    }

    std::erase_if(current.buffers, [](const State::WorldBuffer& buffer) { return buffer.world.expired(); });
}

} // namespace haylen::graphics3d
