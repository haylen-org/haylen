#include "gpu/FrameRules.hpp"

#include <algorithm>

namespace haylen::gpu {

// A device may present a surface once a pass into another surface leaves it, so the swapchain passes of a frame into one surface follow one another. A multisampled window keeps no color across an offscreen pass or a debug group between its swapchain passes, so a swapchain pass that keeps what an earlier one of the frame drew follows it directly.
void FrameRules::beginSwapchainPass(const Device::PassDesc& desc, std::optional<int> surfaceSamples) const {
    if (!surfaceSamples) {
        throw ContractError(ContractError::Rule::Surface);
    }

    if (desc.views != 1) {
        throw ContractError(ContractError::Rule::PassAttachments);
    }

    if (drewSurface(desc.surface) && lastSwapchainSurface != desc.surface) {
        throw ContractError(ContractError::Rule::Surface);
    }

    const bool follows = lastPassSwapchain && lastSwapchainSurface == desc.surface && !interrupted;
    if (desc.load == Device::Load::Keep && follows && lastSwapchainColorOnly != desc.colorOnly) {
        throw ContractError(ContractError::Rule::Surface);
    }

    if (desc.load != Device::Load::Keep || *surfaceSamples == 1 || passes == 0) {
        return;
    }

    if (!follows && drewSurface(desc.surface)) {
        throw ContractError(ContractError::Rule::Surface);
    }
}

void FrameRules::open(const OpenPass& opened, bool swapchain, int surface) {
    pass = opened;
    for (std::size_t index = 0; index < opened.drawnCount; ++index) {
        noteWritten(frameImages, opened.drawn[index].image.id);
    }

    pipeline.reset();
    bindingsApplied = false;
    interrupted = false;
    ++passes;
    lastPassSwapchain = swapchain;
    if (!swapchain) {
        return;
    }

    if (!drewSurface(surface)) {
        swapchainSurfaces.push_back(surface);
    }

    lastSwapchainSurface = surface;
    lastSwapchainColorOnly = opened.targets.colorOnly;
}

bool FrameRules::drewSurface(int surface) const noexcept {
    return std::ranges::find(swapchainSurfaces, surface) != swapchainSurfaces.end();
}

void FrameRules::endPass() {
    requirePass();

    if (pass->bundle) {
        throw ContractError(ContractError::Rule::PassOrder);
    }

    if (debugGroups.size() != pass->debugGroups) {
        throw ContractError(ContractError::Rule::DebugGroup);
    }

    if (pass->query) {
        throw ContractError(ContractError::Rule::Query);
    }

    pass.reset();
    pipeline.reset();
}

FrameRules::OcclusionQuery FrameRules::endOcclusionQuery() {
    applyPassState();

    if (!pass->query) {
        throw ContractError(ContractError::Rule::Query);
    }

    const OcclusionQuery ended{.queries = pass->queries, .index = *pass->query};
    pass->query.reset();
    return ended;
}

// A bundle records outside the passes of the frame, so it leaves the order of the passes and their surfaces as they were.
void FrameRules::beginBundle(const Device::BundleDesc& desc, const Device::Capabilities& capabilities) {
    requireNoPass();

    const PipelineRules::Targets targets = PipelineRules::checkBundle(desc, capabilities);
    passLabel.assign(desc.label);
    pass = OpenPass{.targets = targets, .debugGroups = debugGroups.size(), .bundle = true};
    pipeline.reset();
    bindingsApplied = false;
}

PipelineRules::Targets FrameRules::endBundle() {
    if (!isRecordingBundle()) {
        throw ContractError(ContractError::Rule::PassOrder);
    }

    const PipelineRules::Targets targets = pass->targets;
    pass.reset();
    pipeline.reset();
    return targets;
}

// Every call that records breaks the contract while a native scope is open, since the commands belong to the scope.
void FrameRules::requirePass() const {
    if (nativeScope) {
        throw ContractError(ContractError::Rule::NativeScope);
    }

    if (!pass) {
        throw ContractError(ContractError::Rule::PassOrder);
    }
}

void FrameRules::requireNoPass(ContractError::Rule broken) const {
    if (nativeScope) {
        throw ContractError(ContractError::Rule::NativeScope);
    }

    if (isInsidePass()) {
        throw ContractError(broken);
    }
}

void FrameRules::releaseSurface(int surface) const {
    requireNoPass();

    if (drewSurface(surface)) {
        throw ContractError(ContractError::Rule::Surface);
    }
}

void FrameRules::endNativeScope(std::span<const Device::NativeUse> left) {
    if (!nativeScope || left.size() != nativeUses.size()) {
        throw ContractError(ContractError::Rule::NativeScope);
    }

    for (std::size_t index = 0; index < left.size(); ++index) {
        const Device::NativeUse& use = left[index];
        if (!findUse(nativeUses, use) || findUse(left.first(index), use)) {
            throw ContractError(ContractError::Rule::NativeScope);
        }
    }

    if (nativeScope->insidePass) {
        pipeline.reset();
        bindingsApplied = false;
        appliedBlocks = 0;
        bufferBlocks = 0;
    }

    nativeScope.reset();
    nativeUses.clear();
}

bool FrameRules::findUse(std::span<const Device::NativeUse> uses, const Device::NativeUse& use) noexcept {
    return std::ranges::any_of(uses, [&use](const Device::NativeUse& other) { return use.image.isValid() ? other.image == use.image : other.buffer == use.buffer; });
}

// A compute pass stands between the passes of a frame like an offscreen pass, so a multisampled window keeps no color across it.
void FrameRules::beginComputePass(std::string_view label, const Device::Capabilities& capabilities) {
    requireNoPass();

    if (!capabilities.compute) {
        throw ContractError(ContractError::Rule::Dispatch);
    }

    passLabel.assign(label);
    computePass = OpenComputePass{.debugGroups = debugGroups.size()};
    computePipeline.reset();
    computeBindingsApplied = false;
    interrupted = false;
    ++passes;
    lastPassSwapchain = false;
}

void FrameRules::endComputePass() {
    if (!computePass) {
        throw ContractError(ContractError::Rule::PassOrder);
    }

    if (debugGroups.size() != computePass->debugGroups) {
        throw ContractError(ContractError::Rule::DebugGroup);
    }

    computePass.reset();
    computePipeline.reset();
}

void FrameRules::applyComputePipeline(Device::Pipeline handle, const PipelineRules::Description& applied) {
    if (!computePass) {
        throw ContractError(ContractError::Rule::PassOrder);
    }

    computePipeline = applied;
    appliedComputePipeline = handle;
    computeBindingsApplied = false;
}

const PipelineRules::Description& FrameRules::requireComputePipeline() const {
    if (!computePass) {
        throw ContractError(ContractError::Rule::PassOrder);
    }

    if (!computePipeline) {
        throw ContractError(ContractError::Rule::PipelineState);
    }

    return *computePipeline;
}

void FrameRules::requireDispatch() const {
    const PipelineRules::Description& applied = requireComputePipeline();
    const bool readsBindings = applied.program.blocks != 0 || applied.program.readsResources();
    if (readsBindings && !computeBindingsApplied) {
        throw ContractError(ContractError::Rule::PipelineState);
    }
}

// A dispatch writes what its writable storage slots and its storage image slots name, which no readback of the frame reads before the commit.
void FrameRules::dispatch(int x, int y, int z, const Device::Capabilities& capabilities) {
    requireDispatch();

    for (const int count : {x, y, z}) {
        if (count < 0 || count > capabilities.maxWorkgroupCount) {
            throw ContractError(ContractError::Rule::Dispatch);
        }
    }

    noteDispatchWrites();
}

void FrameRules::dispatchIndirect(Device::Buffer handle, const BufferRules::Description& buffer, std::size_t offset) {
    requireDispatch();
    if (offset > buffer.size || buffer.size - offset < BufferRules::kDispatchArgumentsSize) {
        raise(ContractError::Rule::Dispatch, ContractError::Hazard::OutOfBounds, buffer.label);
    }

    BufferRules::checkIndirectDispatch(buffer, offset);
    if (std::ranges::find(writtenBuffers, handle) != writtenBuffers.end()) {
        raise(ContractError::Rule::Dispatch, ContractError::Hazard::ReadAfterWrite, buffer.label);
    }

    noteDispatchWrites();
}

void FrameRules::noteDispatchWrites() {
    for (const Device::Buffer buffer : writtenBuffers) {
        if (buffer.isValid()) {
            noteWritten(frameBuffers, buffer.id);
        }
    }

    for (const Device::Image image : storedImages) {
        if (image.isValid()) {
            noteWritten(frameImages, image.id);
        }
    }
}

void FrameRules::noteWritten(std::vector<std::uint64_t>& written, std::uint64_t id) {
    if (std::ranges::find(written, id) == written.end()) {
        written.push_back(id);
    }
}

void FrameRules::raise(ContractError::Rule rule, ContractError::Hazard hazard, std::string_view resource) const {
    throw ContractError(rule, hazard, isInsidePass() ? std::string_view(passLabel) : std::string_view(), resource);
}

// A second writable slot writes the buffer once more, and a uniform block or a storage slot that only reads it reads what the dispatch writes.
void FrameRules::checkWrittenOnce(const Device::ComputeBindings& bindings, const ProgramSlots::Description& program, std::size_t written, const BufferRules::Description& buffer) const {
    const Device::Buffer handle = bindings.storageBuffers[written];
    for (std::size_t slot = 0; slot < Device::kMaxStorageBuffers; ++slot) {
        const std::uint32_t bit = 1U << slot;
        if (slot != written && (program.storageBuffers & bit) != 0 && bindings.storageBuffers[slot] == handle) {
            const bool writes = (program.writableStorage & bit) != 0;
            raise(ContractError::Rule::Bindings, writes ? ContractError::Hazard::WriteAfterWrite : ContractError::Hazard::ReadAfterWrite, buffer.label);
        }
    }

    for (std::size_t slot = 0; slot < Device::kMaxBlocks; ++slot) {
        if (readsBlock(program, slot) && bindings.uniformBuffers[slot].buffer == handle) {
            raise(ContractError::Rule::Bindings, ContractError::Hazard::ReadAfterWrite, buffer.label);
        }
    }
}

void FrameRules::checkStorageImageOnce(const Device::ComputeBindings& bindings, const ProgramSlots::Description& program, std::size_t slot, const ImageRules::Description& image) const {
    for (std::size_t earlier = 0; earlier < slot; ++earlier) {
        if ((program.storageImages & (1U << earlier)) != 0 && bindings.storageImages[earlier] == bindings.storageImages[slot]) {
            raise(ContractError::Rule::Bindings, ContractError::Hazard::WriteAfterWrite, image.label);
        }
    }
}

// A storage image slot writes every layer of its mip level, so a texture reaches it when it holds that mip level of the image at all.
void FrameRules::checkNotStored(const Device::ComputeBindings& bindings, const ProgramSlots::Description& program, Device::Image image, const ImageRules::Description& description) const {
    for (std::size_t slot = 0; slot < Device::kMaxStorageImages; ++slot) {
        const Device::StorageImage& storage = bindings.storageImages[slot];
        if ((program.storageImages & (1U << slot)) != 0 && ImageRules::reaches(image, description, storage.image, storage.mipLevel, description.baseLayer)) {
            raise(ContractError::Rule::Bindings, ContractError::Hazard::ReadAfterWrite, description.label);
        }
    }
}

void FrameRules::applyRectangle(const math::Rect2D& pixels) const {
    applyPassState();

    if (pixels.width < 0.0F || pixels.height < 0.0F) {
        throw ContractError(ContractError::Rule::Draw);
    }
}

void FrameRules::applyPassState() const {
    requirePass();

    if (pass->bundle) {
        throw ContractError(ContractError::Rule::Bundle);
    }
}

void FrameRules::applyPipeline(Device::Pipeline handle, const PipelineRules::Description& applied) {
    requirePass();

    if (applied.targets != pass->targets) {
        throw ContractError(ContractError::Rule::PassAttachments);
    }

    pipeline = applied;
    appliedPipeline = handle;
    bindingsApplied = false;
    appliedBlocks = 0;
    bufferBlocks = 0;
}

void FrameRules::destroy(Device::Pipeline handle) noexcept {
    if (pipeline && handle == appliedPipeline) {
        pipeline.reset();
    }

    if (computePipeline && handle == appliedComputePipeline) {
        computePipeline.reset();
    }
}

const PipelineRules::Description& FrameRules::requirePipeline() const {
    requirePass();

    if (!pipeline) {
        throw ContractError(ContractError::Rule::PipelineState);
    }

    return *pipeline;
}

void FrameRules::checkVertexOffset(int offset, const BufferRules::Description& buffer) const {
    if (offset < 0 || static_cast<std::size_t>(offset) >= buffer.size) {
        raise(ContractError::Rule::Bindings, ContractError::Hazard::OutOfBounds, buffer.label);
    }

    if (offset % 4 != 0) {
        throw ContractError(ContractError::Rule::Bindings);
    }
}

void FrameRules::checkIndexOffset(int offset, Device::IndexType type, const BufferRules::Description& buffer) const {
    if (offset < 0) {
        raise(ContractError::Rule::Bindings, ContractError::Hazard::OutOfBounds, buffer.label);
    }

    if (offset % (type == Device::IndexType::Uint16 ? 2 : 4) != 0) {
        throw ContractError(ContractError::Rule::Bindings);
    }
}

// A uniform block of the program reads the uniform buffer that the bindings name at its slot, which `applyUniforms` never fed since the pipeline, so no device has to choose between the two.
void FrameRules::bindUniformBuffer(std::size_t slot, const BufferRules::Description& buffer, std::size_t offset) {
    const std::uint32_t bit = 1U << slot;
    if ((appliedBlocks & bit) != 0) {
        throw ContractError(ContractError::Rule::Uniforms);
    }

    BufferRules::checkUniform(buffer, offset, pipeline->program.blockSizes[slot]);
    checkBundled(buffer);
    bufferBlocks |= bit;
}

void FrameRules::checkBundled(const BufferRules::Description& buffer) const {
    if (pass->bundle && buffer.update == Device::BufferUpdate::Stream) {
        throw ContractError(ContractError::Rule::Bundle);
    }
}

// A texture slot takes an image or a view that the pass does not draw or resolve into at any mip level and layer the slot reads.
void FrameRules::checkTexture(Device::Image image, const ImageRules::Description& description, const ProgramSlots::Texture& slot, const Device::Capabilities& capabilities) const {
    ImageRules::checkSampled(description, slot, capabilities);
    for (std::size_t index = 0; index < pass->drawnCount; ++index) {
        const Subresource& drawn = pass->drawn[index];
        if (ImageRules::reaches(image, description, drawn.image, drawn.mipLevel, drawn.layer)) {
            raise(ContractError::Rule::Bindings, ContractError::Hazard::SampledAttachment, description.label);
        }
    }
}

void FrameRules::applyUniforms(int slot, std::size_t size) {
    const PipelineRules::Description& applied = requirePipeline();
    if (pass->bundle) {
        throw ContractError(ContractError::Rule::Bundle);
    }

    if (slot < 0 || slot >= static_cast<int>(Device::kMaxBlocks) || !readsBlock(applied.program, static_cast<std::size_t>(slot))) {
        throw ContractError(ContractError::Rule::Uniforms);
    }

    const auto index = static_cast<std::size_t>(slot);
    if (size != applied.program.blockSizes[index]) {
        throw ContractError(ContractError::Rule::Uniforms);
    }

    const std::uint32_t bit = 1U << index;
    if ((bufferBlocks & bit) != 0) {
        throw ContractError(ContractError::Rule::Uniforms);
    }

    appliedBlocks |= bit;
}

// The indices of a draw lie inside their buffer, every buffer that steps once for each instance holds a record for each instance of the draw past its offset, and a draw without indices finds each of its vertices inside the other buffers, while only the GPU knows the vertices that indices name.
void FrameRules::draw(int first, int count, int instances) const {
    const PipelineRules::Description& applied = requirePipeline();

    if (first < 0 || count < 0 || instances < 0) {
        throw ContractError(ContractError::Rule::Draw);
    }

    requireDrawInputs(applied);
    const std::size_t end = static_cast<std::size_t>(first) + static_cast<std::size_t>(count);
    const bool indexed = applied.indexType != Device::IndexType::None;
    if (indexed) {
        const std::size_t indexSize = applied.indexType == Device::IndexType::Uint16 ? 2 : 4;
        if (indexOffset + end * indexSize > indexBytes) {
            raise(ContractError::Rule::Draw, ContractError::Hazard::OutOfBounds, indexLabel);
        }
    }

    const std::size_t vertices = indexed ? 0 : end;
    for (std::size_t index = 0; index < applied.bufferCount; ++index) {
        const Device::VertexBufferLayout& layout = applied.buffers[index];
        const std::size_t records = layout.perInstance ? static_cast<std::size_t>(instances) : vertices;
        if (records * static_cast<std::size_t>(layout.stride) > vertexBytes[index]) {
            raise(ContractError::Rule::Draw, ContractError::Hazard::OutOfBounds, vertexLabels[index]);
        }
    }
}

// The GPU writes the counts of indirect draws, so only the records and the count lie inside their buffers here. A pass of several views draws each instance once for each view on some devices, which a count of the GPU cannot take, and OpenGL reads indices from the start of their buffer alone.
void FrameRules::drawIndirect(const Device::IndirectDraws& draws, const BufferRules::Description& arguments, const BufferRules::Description* count, const Device::Capabilities& capabilities) const {
    const PipelineRules::Description& applied = requirePipeline();
    requireDrawInputs(applied);

    const bool indexed = applied.indexType != Device::IndexType::None;
    if (pass->targets.views > 1 || (indexed && indexOffset != 0) || draws.count < 0) {
        throw ContractError(ContractError::Rule::Draw);
    }

    const std::size_t record = indexed ? Device::kIndexedDrawArgumentsSize : Device::kDrawArgumentsSize;
    const std::size_t stride = BufferRules::getDrawStride(draws, indexed);
    BufferRules::checkIndirectDraw(arguments, draws.offset, stride, record);
    if (!BufferRules::holdsRecords(arguments, draws.offset, draws.count, stride, record)) {
        raise(ContractError::Rule::Draw, ContractError::Hazard::OutOfBounds, arguments.label);
    }

    if (count == nullptr) {
        return;
    }

    if (!capabilities.indirectDrawCount) {
        throw ContractError(ContractError::Rule::Draw);
    }

    BufferRules::checkIndirectDraw(*count, draws.countOffset, sizeof(std::uint32_t), sizeof(std::uint32_t));
    if (!BufferRules::holdsRecords(*count, draws.countOffset, 1, sizeof(std::uint32_t), sizeof(std::uint32_t))) {
        raise(ContractError::Rule::Draw, ContractError::Hazard::OutOfBounds, count->label);
    }
}

// A draw reads the bindings and every uniform block of its program applied since its pipeline, which a device may otherwise hold from another pipeline.
void FrameRules::requireDrawInputs(const PipelineRules::Description& applied) const {
    if (applied.readsBindings() && !bindingsApplied) {
        throw ContractError(ContractError::Rule::PipelineState);
    }

    if ((applied.program.blocks & ~(appliedBlocks | bufferBlocks)) != 0) {
        throw ContractError(ContractError::Rule::PipelineState);
    }
}

// A group pushed inside a pass or a compute pass closes in that pass, and one pushed between passes closes between passes, the way every graphics API nests them.
void FrameRules::pushDebugGroup(std::string_view name) {
    if (nativeScope) {
        throw ContractError(ContractError::Rule::NativeScope);
    }

    if (isRecordingBundle()) {
        throw ContractError(ContractError::Rule::Bundle);
    }

    if (name.empty()) {
        throw ContractError(ContractError::Rule::DebugGroup);
    }

    debugGroups.push_back(isInsidePass());
    interrupted = interrupted || !isInsidePass();
}

void FrameRules::popDebugGroup() {
    if (nativeScope) {
        throw ContractError(ContractError::Rule::NativeScope);
    }

    if (isRecordingBundle()) {
        throw ContractError(ContractError::Rule::Bundle);
    }

    if (debugGroups.empty()) {
        throw ContractError(ContractError::Rule::DebugGroup);
    }

    const bool inside = isInsidePass();
    if (debugGroups.back() != inside || (inside && debugGroups.size() <= getPassDebugGroups())) {
        throw ContractError(ContractError::Rule::DebugGroup);
    }

    debugGroups.pop_back();
    interrupted = interrupted || !inside;
}

void FrameRules::writeBuffer(Device::Buffer handle, Device::BufferUpdate update) {
    requireNoPass(ContractError::Rule::BufferWrite);

    if (update == Device::BufferUpdate::Dynamic) {
        interrupted = true;
        noteWritten(frameBuffers, handle.id);
    }
}

void FrameRules::copyBuffer(Device::Buffer destination) {
    requireNoPass(ContractError::Rule::BufferWrite);
    interrupted = true;
    noteWritten(frameBuffers, destination.id);
}

void FrameRules::copyBlocks() {
    requireNoPass(ContractError::Rule::ImageWrite);
    interrupted = true;
}

void FrameRules::writeImages() {
    if (isInsidePass() || passes > 0 || mipmapsGenerated || imagesWritten) {
        throw ContractError(ContractError::Rule::ImageWrite);
    }

    imagesWritten = true;
}

void FrameRules::generateMipmaps() {
    requireNoPass(ContractError::Rule::Mipmaps);
    mipmapsGenerated = true;
    interrupted = true;
}

// A readback copies what the committed frames left, so what the frame that records wrote is not there yet.
void FrameRules::readImage(Device::Image handle, const ImageRules::Description& image) const {
    requireNoPass();

    const Device::Image read = image.isView() ? image.viewed : handle;
    if (std::ranges::find(frameImages, read.id) != frameImages.end()) {
        raise(ContractError::Rule::Readback, ContractError::Hazard::ReadAfterWrite, image.label);
    }
}

void FrameRules::readBuffer(Device::Buffer handle, const BufferRules::Description& buffer) const {
    requireNoPass(ContractError::Rule::Readback);

    if (std::ranges::find(frameBuffers, handle.id) != frameBuffers.end()) {
        raise(ContractError::Rule::Readback, ContractError::Hazard::ReadAfterWrite, buffer.label);
    }
}

void FrameRules::commit() {
    requireNoPass();

    if (!debugGroups.empty()) {
        throw ContractError(ContractError::Rule::DebugGroup);
    }

    ++frame;
    passes = 0;
    swapchainSurfaces.clear();
    lastPassSwapchain = false;
    imagesWritten = false;
    mipmapsGenerated = false;
    frameBuffers.clear();
    frameImages.clear();
}

void FrameRules::abandonFrame() noexcept {
    abandonPass();
    debugGroups.clear();
    ++frame;
    passes = 0;
    swapchainSurfaces.clear();
    lastPassSwapchain = false;
    imagesWritten = false;
    mipmapsGenerated = false;
    frameBuffers.clear();
    frameImages.clear();
}

void FrameRules::beginCapture() {
    requireNoPass();

    if (capturing) {
        throw ContractError(ContractError::Rule::Capture);
    }

    capturing = true;
}

void FrameRules::endCapture() {
    requireNoPass();

    if (!capturing) {
        throw ContractError(ContractError::Rule::Capture);
    }

    capturing = false;
}

} // namespace haylen::gpu
