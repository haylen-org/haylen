#include "haylen/graphics/FrameComposer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <format>
#include <functional>
#include <iterator>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "core/EmbeddedFiles.hpp"
#include "graphics/DeviceState.hpp"
#include "graphics/ImageWriteQueue.hpp"
#include "graphics/PresenterService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/debug/Counters.hpp"
#include "haylen/gpu/SurfaceTurn.hpp"
#include "haylen/graphics/FrameSource.hpp"
#include "haylen/graphics/FrameTarget.hpp"
#include "haylen/graphics/GpuAlgorithms.hpp"
#include "haylen/graphics/ScreenCanvas.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/graphics/TextureSimulation.hpp"

namespace haylen::graphics {

// What the composer keeps between frames and what one frame recorded.
struct FrameComposer::State {
    // An entry of a source in the order of the frame, with the destination it reaches.
    struct Entry {
        FrameSource* source = nullptr;
        std::size_t index = 0;
        std::optional<int> order;
        std::size_t destination = 0;
    };

    // A capture renders once every entry before its end rendered its own passes.
    struct Capture {
        RenderTarget target;
        math::Color clear = math::Color::transparent();
        bool everyFrame = false;
        std::size_t entryEnd = 0;
    };

    // A debug group, whether it was pushed inside a pass and whether the device has it, which a group pushed between passes gets once a pass begins.
    struct DebugGroup {
        std::string_view name;
        bool inPass = false;
        bool pushed = false;
    };

    // A dispatch that the frame runs before the passes of its entries.
    struct QueuedDispatch {
        ComputeProgram program;
        ComputeProgram::Dispatch dispatch;
    };

    // A pass over an image that the frame draws before its dispatches, with the range of its uniform blocks in the list of the blocks of every pass, whose bytes lie in one storage.
    struct QueuedImagePass {
        ImagePass pass;
        std::size_t blockBegin = 0;
        std::size_t blockEnd = 0;
    };

    struct QueuedBlock {
        int slot = 0;
        std::size_t offset = 0;
        std::size_t size = 0;
    };

    // How far the frame took what it brings the GPU before its own passes: the images it writes, the uploads, the settings of the algorithms, the frames that joined it, the queued passes and the queued dispatches. Each step counts as it starts, so a frame that fails goes on after what failed and runs nothing twice.
    struct Progress {
        bool images = false;
        bool uploads = false;
        bool settings = false;
        std::size_t frames = 0;
        std::size_t passes = 0;
        std::size_t dispatches = 0;

        friend bool operator==(const Progress&, const Progress&) = default;
    };

    // The passes that a source added to the render graph, from the first up to the end.
    struct SourcePasses {
        const FrameSource* source = nullptr;
        std::size_t first = 0;
        std::size_t end = 0;
    };

    struct Presentation {
        RenderTarget target;
        int surface = 0;
        math::Vec2 size;
        math::Color clear;
        bool transparent = false;
    };

    // The uniform blocks of the copy of the filter program, laid out under the std140 rules: the turn of the pass in clip space for the vertex stage, and the settings and offsets of the fragment stage.
    struct TurnParams {
        std::array<float, 4> turn{};
    };

    struct CopyParams {
        std::array<float, 4> settings{};
        std::array<float, 4> offset{};
    };

    // The slots of the uniform blocks and of the source image of the filter program.
    static constexpr int kCopyBlock = 0;
    static constexpr int kTurnBlock = 1;
    static constexpr int kSourceImage = 0;

    // The filter program copies an image when the first of its settings is 2, and takes its colors to encoded colors of Display P3 when the second is 1.
    static constexpr float kCopyMode = 2.0F;
    static constexpr float kToDisplayP3 = 1.0F;

    static constexpr gpu::SurfaceTurn::Matrix kIdentity{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F};

    State(FrameComposer& owner, Device& graphics, core::JobSystem& workers) : device(graphics), jobs(workers), graph(graphics), waits(graphics), algorithms(owner), extendedRange(graphics.getGpu().getDynamicRange().extended), displayP3(graphics.getGpu().getGamut().displayP3), convertsToDisplayP3(displayP3 && !extendedRange), enginePresenter(owner), presenter(enginePresenter.getObject()) {}

    // Calls the function, in which the source may add passes, and keeps which passes of the graph are the source's, which lose their functions once it is gone, also when it leaves inside the call.
    template <typename Call> void callSource(FrameSource& source, Call call) {
        const std::size_t first = graph.getPassCount();
        call(source);
        const std::size_t end = graph.getPassCount();
        if (first == end) {
            return;
        }

        if (std::ranges::find(sources, &source) == sources.end()) {
            graph.dropFunctions(first, end);
        } else {
            sourcePasses.push_back({.source = &source, .first = first, .end = end});
        }
    }

    Device& device;
    core::JobSystem& jobs;
    RenderGraph graph;
    PipelineWaits waits;
    GpuAlgorithms algorithms;
    // The range and the colors of the swapchains, which the device settles when it is made. The screen of a swapchain of Display P3 draws in the colors of sRGB into an image of half floats, which keeps the colors beyond sRGB below 0 and above 1, and a swapchain of standard range takes them as encoded colors of Display P3 as the image reaches it.
    bool extendedRange = false;
    bool unseen = false;
    bool displayP3 = false;
    bool convertsToDisplayP3 = false;

    // The presenter of the engine and the presenter that the frames go through, what that presenter needs of the frame that draws, and the number of the frame.
    PresenterService enginePresenter;
    PresenterClient presenter;
    PresenterClient::Needs needs;
    std::uint64_t frameNumber = 0;

    // The images that the presenter asked to keep, with their ids for the frame, whose storage the next frame reuses.
    std::vector<RenderTarget> spareImages;
    std::vector<std::uint64_t> spareIds;

    // How the window of the frame draws: the color that clears it, whether it writes alpha and whether the screen drew into its image first.
    math::Color screenClear = math::Color::black();
    bool screenWritesAlpha = false;
    bool screenImaged = false;
    std::vector<FrameSource*> sources;
    ScreenCanvas* screenCanvas = nullptr;
    Viewport viewport;
    math::Color clearColor = math::Color::black();

    std::vector<Entry> entries;
    std::vector<std::size_t> ordered;
    std::vector<FrameTarget> targets;
    std::vector<SourcePasses> sourcePasses;
    std::vector<Capture> captures;
    std::vector<std::size_t> openCaptures;
    std::vector<std::size_t> closedCaptures;
    std::vector<Presentation> presentations;
    std::vector<gpu::Device::ImageWrite> imageWrites;
    ImageWriteQueue queuedWrites;

    // The composer whose frames render those of this one, what it calls for that, whether the frame that ended waits for it, whether that frame has a transparent window, the composers whose frames joined this one and the writes of the images of them all.
    FrameComposer* outer = nullptr;
    std::function<void()> renderInOuter;
    bool waiting = false;

    // Whether what waits is the queued work alone, and how many frames of the GPU took the queued work.
    bool working = false;
    std::uint64_t submission = 0;
    bool transparent = false;
    std::vector<FrameComposer*> joined;
    std::vector<gpu::Device::ImageWrite> frameWrites;
    Progress progress;
    std::vector<QueuedDispatch> dispatches;
    std::vector<QueuedImagePass> imagePasses;
    std::vector<QueuedBlock> imagePassBlocks;
    std::vector<std::byte> imagePassBytes;
    std::vector<Texture> imagePassTextures;
    std::vector<TextureSimulation> simulations;
    std::vector<DebugGroup> debugGroups;

    // The passes of the frame, which keep the storage of their names, and how many of them the frame ran.
    std::vector<PassInfo> passes;
    std::size_t passCount = 0;

    // The image the screen draws into while an entry reads what lies under it, and the image of the visible area that the frame reads back, with the reads it answers, the ones that wait for the next frame and whether the frame rendered what they read.
    RenderTarget screenImage;
    RenderTarget readImage;
    std::vector<Device::ReadCallback> waitingReads;
    std::vector<Device::ReadCallback> frameReads;
    bool committed = false;

    std::optional<Shader> filter;
    bool passOpen = false;
    bool computePassOpen = false;
    bool bundleOpen = false;
    bool queryOpen = false;
    bool submitting = false;
    bool presenting = false;
    bool presented = false;
    bool windowShown = true;
    bool cutsWindow = false;
    Stats stats;
};

FrameComposer::FrameComposer(Device& device, core::JobSystem& jobs, bool unseen) : state(std::make_unique<State>(*this, device, jobs)) {
    state->unseen = unseen;
}

FrameComposer::~FrameComposer() = default;

void FrameComposer::addSource(FrameSource& source) {
    state->sources.push_back(&source);
}

// The place of a removed source stays empty until no call of the composer goes through the sources, its entries keep their places without a source and its passes in the render graph run no function of it.
void FrameComposer::removeSource(FrameSource& source) noexcept {
    std::ranges::replace(state->sources, &source, nullptr);
    for (State::Entry& entry : state->entries) {
        if (entry.source == &source) {
            entry.source = nullptr;
        }
    }

    for (const State::SourcePasses& added : state->sourcePasses) {
        if (added.source == &source) {
            state->graph.dropFunctions(added.first, added.end);
        }
    }
}

template <typename Visit> void FrameComposer::visitSources(Visit visit) {
    const std::size_t count = state->sources.size();
    for (std::size_t index = 0; index < count; ++index) {
        if (FrameSource* source = state->sources[index]) {
            state->callSource(*source, visit);
        }
    }
}

void FrameComposer::setScreenCanvas(ScreenCanvas* value) noexcept {
    state->screenCanvas = value;
}

ScreenCanvas& FrameComposer::getScreenCanvas() const {
    if (state->screenCanvas == nullptr) {
        throw std::logic_error("No renderer draws the canvas of the screen.");
    }

    return *state->screenCanvas;
}

// A frame that reads the screen back sends every entry into an image of the visible area, which then covers the screen. It also answers the reads that the frame before it left, since that frame failed, was dropped or drew on a device that was lost.
void FrameComposer::beginFrame(const Viewport& viewport, math::Color clearColor) {
    state->needs = state->presenter.getNeeds();
    state->viewport = viewport;
    state->clearColor = clearColor;
    state->stats = {};
    state->waits.beginFrame();
    state->committed = false;
    state->graph.clear();
    state->sourcePasses.clear();
    std::erase(state->sources, nullptr);
    visitSources([this](FrameSource& source) { source.beginFrame(*this); });

    std::ranges::move(state->waitingReads, std::back_inserter(state->frameReads));
    state->waitingReads.clear();
    if (state->frameReads.empty()) {
        return;
    }

    const math::Vec2 size = viewport.getPixelRect().getSize();
    const int width = std::max(1, static_cast<int>(std::lround(size.x)));
    const int height = std::max(1, static_cast<int>(std::lround(size.y)));
    if (!state->readImage.isValid() || state->readImage.getWidth() != width || state->readImage.getHeight() != height) {
        state->readImage = state->device.createRenderTarget(width, height, {.filter = Texture::Filter::Nearest}, {.announcesLoss = false});
    }

    beginCapture(state->readImage, clearColor);
}

const Viewport& FrameComposer::getViewport() const noexcept {
    return state->viewport;
}

math::Color FrameComposer::getClearColor() const noexcept {
    return state->clearColor;
}

Device& FrameComposer::getDevice() const noexcept {
    return state->device;
}

std::size_t FrameComposer::addEntry(FrameSource& source, std::size_t entry, std::optional<int> order) {
    if (state->submitting) {
        throw std::logic_error("The frame renders, so it takes no more entries. Add the entries of a frame while the app draws it.");
    }

    const std::size_t destination = order ? getCurrentDestination() : 0;
    state->entries.push_back({.source = &source, .index = entry, .order = order, .destination = destination});
    return destination;
}

std::size_t FrameComposer::getCurrentDestination() const noexcept {
    return state->openCaptures.empty() ? 0 : state->openCaptures.back() + 1;
}

// The capture of a frame that reads the screen back begins with the frame, before any other.
bool FrameComposer::reachesScreen() const noexcept {
    return state->openCaptures.empty() || (!state->frameReads.empty() && state->openCaptures.size() == 1 && state->openCaptures.front() == 0);
}

// A capture draws into the first color of its target, where the draws of its entries blend.
void FrameComposer::beginCapture(const RenderTarget& target, math::Color clear, bool everyFrame) {
    if (!target.isValid()) {
        throw std::invalid_argument("A capture needs a valid render target.");
    }

    const gpu::Device::PixelFormat format = target.getTexture().getFormat();
    if (!state->device.getGpu().getCapabilities().getFormat(format).blend) {
        throw std::invalid_argument(std::format("A capture draws into the first color of a render target, of the format \"{}\", which the graphics API \"{}\" of this device does not blend into. Give the target a first color whose format support has \"blend\".", core::EnumNames<gpu::Device::PixelFormat>::name(format), state->device.getApiName()));
    }

    visitSources([](FrameSource& source) { source.closeEntry(); });
    state->openCaptures.push_back(state->captures.size());
    state->captures.push_back({.target = target, .clear = clear, .everyFrame = everyFrame});
}

void FrameComposer::endCapture() {
    if (state->openCaptures.empty()) {
        throw std::logic_error("The \"endCapture\" call has no matching \"beginCapture\".");
    }

    visitSources([](FrameSource& source) { source.closeEntry(); });
    state->captures[state->openCaptures.back()].entryEnd = state->entries.size();
    state->closedCaptures.push_back(state->openCaptures.back());
    state->openCaptures.pop_back();
}

bool FrameComposer::isCapturing() const noexcept {
    return !state->openCaptures.empty();
}

// The image of the read of the screen is a capture around the whole frame.
bool FrameComposer::isKeepingImage() const noexcept {
    return std::ranges::any_of(state->openCaptures, [this](std::size_t capture) { return !state->captures[capture].everyFrame; });
}

const RenderTarget& FrameComposer::getCaptureTarget(std::size_t destination) const {
    return state->captures.at(destination - 1).target;
}

void FrameComposer::present(const RenderTarget& target, int surface, math::Vec2 size, math::Color clear, bool transparent) {
    if (!target.isValid() || surface == 0) {
        throw std::invalid_argument("A presentation needs a valid render target and a surface beyond the window.");
    }

    state->presentations.push_back({.target = target, .surface = surface, .size = size, .clear = clear, .transparent = transparent});
}

bool FrameComposer::isUnseen() const noexcept {
    return state->unseen;
}

core::Failure FrameComposer::makeUnseenFailure() {
    return {.code = "unsupported", .message = "Nobody sees this app, as on a dedicated server, so it draws no picture to take. Take the picture in an app with a window."};
}

void FrameComposer::dropDraws() {
    State& current = *state;
    if (current.entries.empty() && current.captures.empty() && current.presentations.empty()) {
        return;
    }

    beginFrame(Viewport(current.viewport), current.clearColor);
    endSources();
}

void FrameComposer::readScreen(Device::ReadCallback done, core::Lifetime owner) {
    if (state->unseen) {
        owner.guard(std::move(done))(makeUnseenFailure());
        return;
    }

    state->waitingReads.push_back(owner.guard(std::move(done)));
}

bool FrameComposer::isReadingScreen() const noexcept {
    return !state->waitingReads.empty() || !state->frameReads.empty();
}

void FrameComposer::cancelScreenReads() noexcept {
    state->waitingReads.clear();
    state->frameReads.clear();
}

RenderGraph& FrameComposer::getRenderGraph() noexcept {
    return state->graph;
}

const RenderGraph& FrameComposer::getRenderGraph() const noexcept {
    return state->graph;
}

void FrameComposer::addImageWrite(const gpu::Device::ImageWrite& write) {
    state->imageWrites.push_back(write);
}

void FrameComposer::queueImageWrite(const gpu::Device::ImageWrite& write) {
    State& current = *state;
    if (current.progress.images) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The frame wrote its images already. Write images before the frame renders, such as in an update or in the \"prepare\" of a frame source.");
    }

    current.device.state->work.addWrite(write.pixels.size());
    current.queuedWrites.add(write);
}

void FrameComposer::dropImageWrites(gpu::Device::Image image) noexcept {
    state->queuedWrites.drop(image);
}

bool FrameComposer::hasWrittenImages() const noexcept {
    return state->progress.images;
}

void FrameComposer::beginPass(const gpu::Device::PassDesc& desc) {
    requireNoPass();
    pushPendingGroups();
    state->device.getGpu().beginPass(desc);
    state->device.noteWritten(desc);
    state->passOpen = true;

    PassInfo& pass = recordPass(desc.label);
    pass.views = desc.views;
    pass.colorCount = desc.colors.size();
    std::ranges::transform(desc.colors, pass.colors.begin(), [](const gpu::Device::ColorAttachment& color) { return PassInfo::Attachment{.load = color.load, .store = color.store, .resolves = color.resolve.isValid()}; });
    if (const std::optional<gpu::Device::DepthStencilAttachment>& depth = desc.depthStencil) {
        pass.depth = PassInfo::Attachment{.load = depth->depthLoad, .store = depth->depthStore, .resolves = depth->resolve.isValid()};
    }

    // The swapchain of a surface is the one color of a pass without images.
    if (desc.colors.empty() && !desc.depthStencil) {
        pass.surface = desc.surface;
        pass.colors.front() = {.load = desc.load};
        pass.colorCount = 1;
    }
}

void FrameComposer::endPass() {
    requireClosed();
    state->device.getGpu().endPass();
    state->passOpen = false;
}

std::span<const FrameComposer::PassInfo> FrameComposer::getPasses() const noexcept {
    return std::span(state->passes).first(state->passCount);
}

FrameComposer::PassInfo& FrameComposer::recordPass(std::string_view label) {
    State& current = *state;
    if (current.passCount == current.passes.size()) {
        current.passes.emplace_back();
    }

    PassInfo& pass = current.passes[current.passCount++];
    pass.label = label;
    pass.group.clear();
    for (const State::DebugGroup& group : current.debugGroups) {
        pass.group += pass.group.empty() ? "" : "/";
        pass.group += group.name;
    }

    pass.compute = false;
    pass.surface.reset();
    pass.views = 1;
    pass.colorCount = 0;
    pass.depth.reset();
    return pass;
}

bool FrameComposer::isPassOpen() const noexcept {
    return state->passOpen;
}

void FrameComposer::dispatch(const ComputeProgram& program, const ComputeProgram::Dispatch& dispatch) {
    State& current = *state;
    if (current.submitting) {
        throw std::logic_error("The frame renders, so it takes no more dispatches. Dispatch the compute programs of a frame while the app draws it.");
    }

    program.check(current.device, dispatch);
    current.device.state->work.addPass();
    current.dispatches.push_back({.program = program, .dispatch = dispatch});
}

void FrameComposer::addImagePass(ImagePass pass, std::span<const ImagePass::Block> blocks, std::span<const Texture> textures) {
    State& current = *state;
    if (current.submitting) {
        throw std::logic_error("The frame renders, so it takes no more passes over images. Step a simulation while the app updates or draws the frame.");
    }

    current.device.state->work.addPass();
    const std::size_t begin = current.imagePassBlocks.size();
    for (const ImagePass::Block& block : blocks) {
        current.imagePassBlocks.push_back({.slot = block.slot, .offset = current.imagePassBytes.size(), .size = block.bytes.size()});
        current.imagePassBytes.insert(current.imagePassBytes.end(), block.bytes.begin(), block.bytes.end());
    }

    current.imagePassTextures.insert(current.imagePassTextures.end(), textures.begin(), textures.end());
    current.imagePasses.push_back({.pass = std::move(pass), .blockBegin = begin, .blockEnd = current.imagePassBlocks.size()});
}

void FrameComposer::followSimulation(const TextureSimulation& simulation) {
    if (std::ranges::find(state->simulations, simulation) == state->simulations.end()) {
        state->simulations.push_back(simulation);
    }
}

bool FrameComposer::isFollowingSimulations() const noexcept {
    return !state->simulations.empty();
}

// A simulation leaves the list before it goes on, so one that fails is reported once and the others go on in the next frame.
bool FrameComposer::advanceSimulations() {
    std::vector<TextureSimulation>& followed = state->simulations;
    bool holding = false;
    for (std::size_t index = 0; index < followed.size();) {
        const TextureSimulation simulation = followed[index];
        followed.erase(followed.begin() + static_cast<std::ptrdiff_t>(index));
        const TextureSimulation::Progress progress = simulation.advance(*this);
        if (progress == TextureSimulation::Progress::Ready) {
            continue;
        }

        holding = holding || progress == TextureSimulation::Progress::Holding;
        followed.insert(followed.begin() + static_cast<std::ptrdiff_t>(index), simulation);
        ++index;
    }

    return holding;
}

PipelineWaits& FrameComposer::getPipelineWaits() noexcept {
    return state->waits;
}

GpuAlgorithms& FrameComposer::getAlgorithms() noexcept {
    return state->algorithms;
}

void FrameComposer::beginComputePass(std::string_view label) {
    requireNoPass();
    state->device.getGpu().beginComputePass(label);
    state->computePassOpen = true;
    recordPass(label).compute = true;
}

void FrameComposer::endComputePass() {
    state->device.getGpu().endComputePass();
    state->computePassOpen = false;
}

bool FrameComposer::isComputePassOpen() const noexcept {
    return state->computePassOpen;
}

void FrameComposer::beginBundle(const gpu::Device::BundleDesc& desc) {
    state->device.getGpu().beginBundle(desc);
    state->bundleOpen = true;
}

gpu::Device::Bundle FrameComposer::endBundle() {
    const gpu::Device::Bundle bundle = state->device.getGpu().endBundle();
    state->bundleOpen = false;
    return bundle;
}

void FrameComposer::beginOcclusionQuery(int index) {
    state->device.getGpu().beginOcclusionQuery(index);
    state->queryOpen = true;
}

void FrameComposer::endOcclusionQuery() {
    state->device.getGpu().endOcclusionQuery();
    state->queryOpen = false;
}

// Every pixel of the image takes what the pass draws, so the pass loads nothing of what the image held.
void FrameComposer::runImagePasses() {
    State& current = *state;
    gpu::Device& gpu = current.device.getGpu();
    while (current.progress.passes < current.imagePasses.size()) {
        const State::QueuedImagePass& queued = current.imagePasses[current.progress.passes++];
        const ImagePass& pass = queued.pass;
        const gpu::Device::ColorAttachment color{.image = pass.image, .load = gpu::Device::Load::DontCare};
        beginPass({.colors = std::span(&color, 1), .label = pass.label});
        const math::Rect2D area{0.0F, 0.0F, static_cast<float>(pass.width), static_cast<float>(pass.height)};
        gpu.applyViewport(area);
        gpu.applyScissor(area);
        gpu.applyPipeline(pass.pipeline);
        gpu.applyBindings(pass.bindings);

        for (std::size_t index = queued.blockBegin; index < queued.blockEnd; ++index) {
            const State::QueuedBlock& block = current.imagePassBlocks[index];
            gpu.applyUniforms(block.slot, std::span<const std::byte>(current.imagePassBytes).subspan(block.offset, block.size));
        }

        gpu.draw(0, 3, 1);
        ++current.stats.drawCalls;
        endPass();
    }
}

// The dispatches of the frame run in one compute pass, and each one is checked again, since a shader may take new contents between the call and the frame.
void FrameComposer::runDispatches() {
    State& current = *state;
    if (current.progress.dispatches == current.dispatches.size()) {
        return;
    }

    Device& device = current.device;
    gpu::Device& gpu = device.getGpu();
    beginComputePass("haylen-compute");
    while (current.progress.dispatches < current.dispatches.size()) {
        const State::QueuedDispatch& queued = current.dispatches[current.progress.dispatches++];
        const ComputeProgram& program = queued.program;
        const ComputeProgram::Dispatch& dispatch = queued.dispatch;
        program.check(device, dispatch);
        gpu.applyComputePipeline(program.getPipeline(device));
        gpu.applyComputeBindings(program.bind(device, dispatch));
        if (dispatch.indirect.isValid()) {
            gpu.dispatchIndirect(dispatch.indirect.getGpuBuffer(), dispatch.indirectOffset);
        } else {
            gpu.dispatch(dispatch.groups[0], dispatch.groups[1], dispatch.groups[2]);
        }
    }

    endComputePass();
}

void FrameComposer::pushDebugGroup(std::string_view name) {
    State& current = *state;
    current.debugGroups.push_back({.name = name, .inPass = current.passOpen, .pushed = current.passOpen});
    if (current.passOpen) {
        current.device.getGpu().pushDebugGroup(name);
    }
}

void FrameComposer::popDebugGroup() {
    State& current = *state;
    if (current.debugGroups.empty()) {
        throw std::logic_error("The \"popDebugGroup\" call of the frame composer has no matching \"pushDebugGroup\".");
    }

    const State::DebugGroup group = current.debugGroups.back();
    if (group.inPass != current.passOpen) {
        const std::string_view opened = group.inPass ? "inside a pass" : "between passes";
        const std::string_view closes = group.inPass ? "between passes" : "inside a pass";
        throw std::logic_error(std::format("The debug group \"{}\" opened {} and cannot close {}. Close every debug group where it opened.", group.name, opened, closes));
    }

    current.debugGroups.pop_back();
    if (group.pushed) {
        current.device.getGpu().popDebugGroup();
    }
}

std::size_t FrameComposer::getDebugGroupDepth() const noexcept {
    return state->debugGroups.size();
}

void FrameComposer::pushPendingGroups() {
    for (State::DebugGroup& group : state->debugGroups) {
        if (!group.pushed) {
            state->device.getGpu().pushDebugGroup(group.name);
            group.pushed = true;
        }
    }
}

void FrameComposer::joinFrames(FrameComposer& composer, std::function<void()> render) {
    state->outer = &composer;
    state->renderInOuter = std::move(render);
}

bool FrameComposer::isWaiting() const noexcept {
    return state->waiting;
}

bool FrameComposer::hasCommittedFrame() const noexcept {
    return state->committed;
}

// A frame waits past the one around it only while that one runs no work on the GPU, such as in the background, so its queued work stays for the next frame.
void FrameComposer::dropFrame() noexcept {
    State& current = *state;
    if (!current.waiting) {
        return;
    }

    std::erase(current.outer->state->joined, this);
    const bool working = current.working;
    dropJoined();
    if (!working) {
        endSources();
    }
}

void FrameComposer::holdWork(bool value) noexcept {
    state->device.state->work.setHeld(value);
}

bool FrameComposer::isHoldingWork() const noexcept {
    return state->device.state->work.isHeld();
}

std::uint64_t FrameComposer::getSubmission() const noexcept {
    return state->submission;
}

// A read or a compression goes on in every frame of the GPU until it answered.
bool FrameComposer::hasWork() const noexcept {
    const State& current = *state;
    const Device& device = current.device;
    const bool queued = !current.imagePasses.empty() || !current.dispatches.empty() || !current.joined.empty();
    return queued || !device.state->work.isEmpty() || device.getPendingReadCount() > 0 || device.getPendingCompressionCount() > 0;
}

void FrameComposer::submitWork() {
    State& current = *state;
    if (!hasWork()) {
        return;
    }

    current.passCount = 0;
    current.stats = {};
    current.working = true;
    if (current.outer != nullptr) {
        current.outer->state->joined.push_back(this);
        current.waiting = true;
        return;
    }

    try {
        writeImages();
    } catch (...) {
        closeFailedFrame();
    }

    renderFrame();
}

void FrameComposer::dropWork() noexcept {
    State& current = *state;
    current.progress = {};
    current.dispatches.clear();
    current.queuedWrites.clear();
    current.algorithms.finishFrame();
    current.imagePasses.clear();
    current.imagePassBlocks.clear();
    current.imagePassBytes.clear();
    current.imagePassTextures.clear();
    current.device.state->work.clear();
    ++current.submission;
}

void FrameComposer::endFrame(bool transparent) {
    State& current = *state;
    current.transparent = transparent;
    try {
        prepareFrame();
        if (current.outer != nullptr) {
            current.outer->state->joined.push_back(this);
            current.waiting = true;
            return;
        }

        writeImages();
    } catch (...) {
        closeFailedFrame();
    }

    renderFrame();
}

void FrameComposer::prepareFrame() {
    State& current = *state;
    current.passCount = 0;
    current.presenter.mark(PresenterClient::FrameMarker::RenderSubmitStart, current.frameNumber);
    visitSources([](FrameSource& source) { source.closeEntry(); });
    while (!current.openCaptures.empty()) {
        endCapture();
    }

    visitSources([this](FrameSource& source) { source.prepare(*this); });
}

// A device takes the images of a frame in one call before its first pass, so the images of the frames that joined this one go with its own.
void FrameComposer::writeImages() {
    State& current = *state;
    current.frameWrites.clear();
    gatherWrites(current.frameWrites);
    if (!current.frameWrites.empty()) {
        current.device.getGpu().writeImages(current.frameWrites);
    }
}

void FrameComposer::gatherWrites(std::vector<gpu::Device::ImageWrite>& writes) {
    State& current = *state;
    current.progress.images = true;
    for (FrameComposer* inner : current.joined) {
        inner->gatherWrites(writes);
    }

    current.stats.uploadedBytes += current.device.gatherUploads(writes);
    writes.insert(writes.end(), current.imageWrites.begin(), current.imageWrites.end());

    const std::span<const gpu::Device::ImageWrite> queued = current.queuedWrites.getWrites();
    writes.insert(writes.end(), queued.begin(), queued.end());
    for (const gpu::Device::ImageWrite& write : queued) {
        current.stats.uploadedBytes += write.pixels.size();
    }
}

void FrameComposer::renderFrame() {
    State& current = *state;
    if (current.working) {
        renderWork();
        return;
    }

    try {
        finishUploads();
        visitSources([this](FrameSource& source) { source.upload(*this); });

        current.submitting = true;
        runWork();
        buildGraph();
        current.graph.compile();
        current.graph.execute(*this);
        renderPresentations();
        requireNoPass();
        if (!current.debugGroups.empty()) {
            throw std::logic_error(std::format("The debug group \"{}\" is still open as the frame ends. Pop every debug group in the frame that pushed it.", current.debugGroups.back().name));
        }

        current.presenting = true;
        current.presented = false;
        present();
        current.presenting = false;
        if (!current.presented) {
            throw std::logic_error("A presenter of a plugin left the frame without presenting it. Hand every frame that the presenter receives to the \"present\" of the presenter that it wraps.");
        }

        current.submitting = false;
    } catch (...) {
        closeFailedFrame();
    }

    finishFrame();
}

// No pass of the frame draws into a swapchain, so it presents nothing.
void FrameComposer::renderWork() {
    State& current = *state;
    try {
        finishUploads();
        current.submitting = true;
        runWork();
        current.device.drawCompressions();
        current.device.drawTextureReads();
        current.device.gatherReads();
        current.submitting = false;
        current.device.getGpu().commit();
    } catch (...) {
        closeFailedFrame();
    }

    finishWork();
}

void FrameComposer::finishUploads() {
    state->progress.uploads = true;
    state->device.finishUploads();
}

// The frames that joined this one render first, since what this one draws samples their images.
void FrameComposer::runWork() {
    State& current = *state;
    while (current.progress.frames < current.joined.size()) {
        current.joined[current.progress.frames++]->state->renderInOuter();
    }

    current.device.drawImageClears(*this);
    if (!current.progress.settings) {
        current.progress.settings = true;
        current.algorithms.upload();
    }

    runImagePasses();
    runDispatches();
}

// Nothing asks again for what the app queued once, such as a step of a simulation, so a frame that failed still runs the rest of it, with the values that the frame wrote. The device runs nothing once it is lost. A step that fails without counting ends the work, since it would fail again.
void FrameComposer::finishFailedWork(core::FailureList& failures) {
    State& current = *state;
    std::optional<State::Progress> before;
    while (before != current.progress && !current.device.getGpu().isLost()) {
        before = current.progress;
        try {
            if (current.outer == nullptr && !current.progress.images) {
                writeImages();
            }

            if (!current.progress.uploads) {
                finishUploads();
            }

            runWork();
            return;
        } catch (...) {
            closeFailedPasses();
            failures.add(std::current_exception());
        }
    }
}

// What a plugin leaves open would break the next call of the engine, so that call names what is open instead.
void FrameComposer::requireClosed() const {
    const State& current = *state;
    if (current.device.state->nativeScopeOpen) {
        refuseOpen("native scope");
    }

    if (current.bundleOpen) {
        refuseOpen("bundle");
    }

    if (current.queryOpen) {
        refuseOpen("occlusion query");
    }
}

void FrameComposer::requireNoPass() const {
    requireClosed();
    if (state->passOpen) {
        refuseOpen("pass");
    }

    if (state->computePassOpen) {
        refuseOpen("compute pass");
    }
}

void FrameComposer::refuseOpen(std::string_view open) {
    throw std::logic_error(std::format("The {} that began last is still open as the frame goes on. End it in the call that began it.", open));
}

// A draw can still fail inside a pass, such as a material whose program the GPU device rejects, and a plugin inside its native scope, so the scope, the groups and the pass close and the frame ends before the error goes on, and the next frame starts clean. The groups of the pass close before it ends and the others after it.
void FrameComposer::closeFailedPasses() {
    State& current = *state;
    gpu::Device& gpu = current.device.getGpu();
    current.device.closeNativeScope();
    if (current.bundleOpen) {
        gpu.destroy(endBundle());
    }

    if (current.queryOpen) {
        endOcclusionQuery();
    }

    while (!current.debugGroups.empty() && current.debugGroups.back().inPass) {
        current.debugGroups.pop_back();
        gpu.popDebugGroup();
    }

    if (current.passOpen) {
        endPass();
    }

    if (current.computePassOpen) {
        endComputePass();
    }

    for (auto group = current.debugGroups.rbegin(); group != current.debugGroups.rend(); ++group) {
        if (group->pushed) {
            gpu.popDebugGroup();
        }
    }

    current.debugGroups.clear();
}

// A frame that failed before it joined the frame of another composer joins it with its queued work alone, and every other one submits what it recorded. The caller sees the failure of the frame, and the log those of the work that ran after it.
void FrameComposer::closeFailedFrame() {
    State& current = *state;
    core::FailureList failures;
    failures.add(std::current_exception());
    closeFailedPasses();
    current.presenting = false;
    if (current.outer != nullptr && !current.waiting) {
        endSources();
        submitWork();
        failures.raise();
        return;
    }

    current.submitting = true;
    finishFailedWork(failures);
    current.submitting = false;
    current.device.getGpu().commit();
    if (current.working) {
        finishWork();
    } else {
        finishFrame();
    }

    failures.raise();
}

void FrameComposer::setWindowShown(bool value) noexcept {
    state->windowShown = value;
}

void FrameComposer::cutWindow() noexcept {
    state->cutsWindow = true;
}

// A device that was lost inside the frame keeps the reads and the capture until its loss is handled, which asks again for what the engine reads and ends the others with the reason.
void FrameComposer::processReads() {
    State& current = *state;
    if (current.device.getGpu().isLost()) {
        return;
    }

    current.device.processCapture();
    if (current.committed) {
        for (Device::ReadCallback& done : current.frameReads) {
            current.device.readTarget(current.readImage, std::move(done));
        }

        current.frameReads.clear();
    }

    current.device.processReads(current.jobs);
}

const FrameComposer::Stats& FrameComposer::getStats() const noexcept {
    return state->stats;
}

void FrameComposer::reportStats(debug::Counters& counters) const {
    const State& current = *state;
    counters.add("passes", "Passes", current.stats.passes);
    counters.add("drawCalls", "Draw calls", current.stats.drawCalls);
    counters.add("uploadedBytes", "Uploaded bytes", current.stats.uploadedBytes);
    const gpu::Device::PipelineCounts pipelines = current.device.getGpu().getPipelineCounts();
    counters.add("pipelinesCompiled", "Pipelines compiled", pipelines.compiled);
    counters.add("pipelinesRestored", "Pipelines restored", pipelines.restored);
    for (const FrameSource* source : current.sources) {
        if (source != nullptr) {
            source->reportStats(counters);
        }
    }
}

// The passes that the sources added while the app drew come first. Every entry then adds its own passes in the order the entries began, a capture draws as soon as the entries before its end did, and the screen draws last. The passes of the sources keep a reference to their destinations, which the reserved storage keeps in their places.
void FrameComposer::buildGraph() {
    State& current = *state;
    current.targets.clear();
    current.targets.reserve(current.captures.size() + 2);

    std::size_t nextCapture = 0;
    for (std::size_t index = 0; index < current.entries.size(); ++index) {
        while (nextCapture < current.closedCaptures.size() && current.captures[current.closedCaptures[nextCapture]].entryEnd <= index) {
            addCapture(current.closedCaptures[nextCapture++]);
        }

        addSourcePasses(index, [this](FrameSource& source, std::size_t entry) { source.addOffscreenPasses(*this, entry); });
    }

    while (nextCapture < current.closedCaptures.size()) {
        addCapture(current.closedCaptures[nextCapture++]);
    }

    // clang-format off
    current.graph.addStep("haylen-texture-reads", [this](const RenderGraph&) {
        state->device.drawCompressions();
        state->device.drawTextureReads();
    });
    // clang-format on
    if (current.windowShown) {
        addScreen(current.transparent);
    }
}

template <typename Add> void FrameComposer::addSourcePasses(std::size_t entry, Add add) {
    State& current = *state;
    const State::Entry added = current.entries[entry];
    if (added.source == nullptr) {
        return;
    }

    current.callSource(*added.source, [&add, &added](FrameSource& source) { add(source, added.index); });
}

void FrameComposer::addCapture(std::size_t index) {
    State& current = *state;
    const State::Capture& capture = current.captures[index];
    current.graph.pushGroup("haylen-capture");
    FrameTarget& target = addImageTarget("haylen-capture", capture.target, false, capture.clear.getPremultiplied(), index + 1);
    compositeEntries(target);
    addMipmaps(capture.target, target.getImage());
    current.graph.popGroup();
}

void FrameComposer::addMipmaps(const RenderTarget& target, RenderGraph::Resource drawn) {
    if (target.getTexture().getResource()->getMipLevels() < 2) {
        return;
    }

    RenderGraph& graph = state->graph;
    const RenderGraph::Pass step = graph.addStep("haylen-mipmaps", [this, &target](const RenderGraph&) { state->device.generateMipmaps(target); });
    graph.read(step, drawn);
}

// The frame of an opaque window clears its alpha to 1 and never writes it, whatever the clear color and the blends of the app, unless the frame cuts shapes out of the window, and a transparent window holds premultiplied colors. A screen whose entries read what lies under them, whose swapchain takes encoded colors of Display P3 or whose presenter takes the image of the screen draws into its image first, and the pass of the swapchain copies that image, then the image of a frame read back covers the visible area. The swapchain pass of a presenter that takes the image is its own to draw.
void FrameComposer::addScreen(bool transparent) {
    State& current = *state;
    current.screenClear = transparent ? current.clearColor.getPremultiplied() : current.clearColor.withAlpha(1.0F);
    current.screenWritesAlpha = transparent || current.cutsWindow;
    const bool reads = std::ranges::any_of(current.sources, [](const FrameSource* source) { return source != nullptr && source->readsScreen(); });
    current.screenImaged = reads || current.convertsToDisplayP3 || current.needs.screenImage;
    if (!current.screenImaged) {
        current.screenImage = {};
        addWindow(nullptr);
        return;
    }

    const math::Vec2 size = current.viewport.getFramebufferSize();
    const int width = std::max(1, static_cast<int>(std::lround(size.x)));
    const int height = std::max(1, static_cast<int>(std::lround(size.y)));
    const gpu::Device::PixelFormat format = getScreenFormat();
    if (!current.screenImage.isValid() || current.screenImage.getWidth() != width || current.screenImage.getHeight() != height) {
        current.screenImage = current.device.createRenderTarget(width, height, {.filter = Texture::Filter::Nearest}, {.colorFormats = {format}, .announcesLoss = false});
    }

    current.graph.pushGroup("haylen-screen");
    FrameTarget& target = addImageTarget("haylen-screen-image", current.screenImage, current.screenWritesAlpha, current.screenClear, 0);
    compositeEntries(target);
    current.graph.popGroup();
    if (!current.needs.screenImage) {
        const RenderGraph::Resource screen = target.getImage();
        addWindow(&screen);
    }
}

// The window has its color alone unless its entries draw straight into it and a source uses its depth, and since the sources join as their plugins start, the choice holds from frame to frame and no pipeline compiles again for it.
void FrameComposer::addWindow(const RenderGraph::Resource* screen) {
    State& current = *state;
    const math::Vec2 size = current.viewport.getFramebufferSize();
    const int width = std::max(1, static_cast<int>(std::lround(size.x)));
    const int height = std::max(1, static_cast<int>(std::lround(size.y)));
    const bool colorOnly = screen != nullptr || std::ranges::none_of(current.sources, [](const FrameSource* source) { return source != nullptr && source->usesWindowDepth(); });
    current.graph.pushGroup("haylen-screen");
    FrameTarget& window = addTarget("haylen-swapchain", current.graph.importSwapchain("haylen-swapchain", width, height, 0, colorOnly), makeWindowPass(colorOnly), current.screenClear);
    if (screen != nullptr) {
        const RenderGraph::Pass copied = window.addPass("haylen-screen-copy", [this, &window](const RenderGraph&) { copyScreen(window.getPass()); });
        current.graph.read(copied, *screen);
    } else {
        compositeEntries(window);
    }

    if (!current.frameReads.empty()) {
        window.addPass("haylen-screen-read", [this, &window](const RenderGraph&) { copyRead(window.getPass()); });
    }

    current.graph.popGroup();
}

FramePass FrameComposer::makeWindowPass(bool colorOnly) const noexcept {
    const math::Vec2 framebuffer = state->viewport.getFramebufferSize();
    return {.kind = FramePass::Kind::Swapchain, .transparent = state->screenWritesAlpha, .colorOnly = colorOnly, .bounds = {0.0F, 0.0F, framebuffer.x, framebuffer.y}};
}

void FrameComposer::copyScreen(const FramePass& pass) {
    const math::Vec2 size = state->screenImage.getSize();
    copy(state->screenImage, {0.0F, 0.0F, size.x, size.y}, pass, false, Texture::Filter::Nearest);
}

void FrameComposer::copyRead(const FramePass& pass) {
    copy(state->readImage, state->viewport.getPixelRect(), pass, true, Texture::Filter::Nearest);
}

// The image of a screen of extended range or of Display P3 holds half floats, so the light above the white of standard content and the colors beyond sRGB reach the swapchain.
gpu::Device::PixelFormat FrameComposer::getScreenFormat() const noexcept {
    const bool floats = state->extendedRange || state->displayP3;
    return floats ? gpu::Device::PixelFormat::Rgba16Float : gpu::Device::PixelFormat::Rgba8;
}

// The markers of the presentation surround the call of the presenter, which submits and presents the frame.
void FrameComposer::present() {
    State& current = *state;
    const math::Vec2 size = current.viewport.getFramebufferSize();
    keepSpareImages(size);
    current.spareIds.clear();
    for (const RenderTarget& spare : current.spareImages) {
        current.spareIds.push_back(spare.getTexture().getResource()->getImage().id);
    }

    const bool handsScreen = current.needs.screenImage && current.windowShown;
    const std::uint64_t screen = handsScreen ? current.screenImage.getTexture().getResource()->getImage().id : 0;
    const PresenterClient::Frame frame{.number = current.frameNumber, .screen = screen, .spares = current.spareIds, .size = size, .shown = current.windowShown};
    current.presenter.mark(PresenterClient::FrameMarker::RenderSubmitEnd, current.frameNumber);
    current.presenter.mark(PresenterClient::FrameMarker::PresentStart, current.frameNumber);
    current.presenter.present(frame);
    current.presenter.mark(PresenterClient::FrameMarker::PresentEnd, current.frameNumber);
}

// The spare images follow the size of the framebuffer and the format of the image of the screen, so a presenter writes its frames in the colors of the screen.
void FrameComposer::keepSpareImages(math::Vec2 size) {
    State& current = *state;
    const int width = std::max(1, static_cast<int>(std::lround(size.x)));
    const int height = std::max(1, static_cast<int>(std::lround(size.y)));
    const gpu::Device::PixelFormat format = getScreenFormat();
    current.spareImages.resize(current.needs.spareImages);
    for (RenderTarget& spare : current.spareImages) {
        if (!spare.isValid() || spare.getWidth() != width || spare.getHeight() != height) {
            spare = current.device.createRenderTarget(width, height, {.filter = Texture::Filter::Nearest}, {.colorFormats = {format}, .announcesLoss = false});
        }
    }
}

HaylenObject FrameComposer::getPresenterObject() noexcept {
    return state->enginePresenter.getObject();
}

void FrameComposer::setPresenter(PresenterClient value) noexcept {
    state->presenter = value;
}

PresenterClient FrameComposer::getPresenter() const noexcept {
    return state->presenter;
}

void FrameComposer::setFrameNumber(std::uint64_t value) noexcept {
    state->frameNumber = value;
}

void FrameComposer::presentFrame(const PresenterClient::Frame& frame) {
    State& current = *state;
    if (!current.presenting || frame.number != current.frameNumber) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A presenter presents only the frame that the composer hands it, while that frame presents.");
    }

    const bool handed = current.needs.screenImage && current.windowShown;
    if (frame.screen != 0 && (!handed || frame.screen != current.screenImage.getTexture().getResource()->getImage().id)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A presenter presents the frame with the image of the screen that the frame handed it, or with none.");
    }

    if (frame.screen != 0) {
        const FramePass pass = makeWindowPass(true);
        pushDebugGroup("haylen-presenter");
        beginPass({.load = gpu::Device::Load::Clear, .clear = current.screenClear, .label = "haylen-swapchain-pass", .colorOnly = true});
        ++current.stats.passes;
        copyScreen(pass);
        if (!current.frameReads.empty()) {
            copyRead(pass);
        }

        endPass();
        popDebugGroup();
    }

    current.device.gatherReads();
    current.device.getGpu().commit();
    current.presented = true;
    current.committed = true;
}

// An image that a presenter inserts is a frame of the GPU device of its own, whose submission takes along what the frame recorded until then, so the frame that the presenter presents next holds the passes that come after it.
void FrameComposer::presentImage(std::uint64_t image, int surface) {
    State& current = *state;
    if (!current.presenting) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A presenter presents an image only while a frame presents.");
    }

    const RenderTarget* handed = findHandedImage(image);
    if (handed == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, "A presenter presents only the image of the screen and the spare images that the frame handed it.");
    }

    if (surface == 0) {
        if (!current.windowShown) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, "The window shows nothing, so no image presents on it.");
        }

        drawImageInto(*handed, 0, current.viewport.getFramebufferSize(), current.screenClear, current.screenWritesAlpha, "haylen-presented-image-pass");
        current.device.getGpu().commit();
        return;
    }

    const auto shown = std::ranges::find(current.presentations, surface, &State::Presentation::surface);
    if (shown == current.presentations.end()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The frame shows nothing on the surface {}, so no image presents on it.", surface));
    }

    drawImageInto(*handed, surface, shown->size, shown->clear, shown->transparent, "haylen-presented-image-pass");
    current.device.getGpu().commit();
}

const RenderTarget* FrameComposer::findHandedImage(std::uint64_t image) const noexcept {
    const State& current = *state;
    if (current.needs.screenImage && current.screenImage.isValid() && current.screenImage.getTexture().getResource()->getImage().id == image) {
        return &current.screenImage;
    }

    for (const RenderTarget& spare : current.spareImages) {
        if (spare.getTexture().getResource()->getImage().id == image) {
            return &spare;
        }
    }

    return nullptr;
}

// Each presented image reaches the listeners of its output first and then reaches its surface.
void FrameComposer::renderPresentations() {
    for (const State::Presentation& presentation : state->presentations) {
        outputDrawn.emit({.surface = presentation.surface, .image = presentation.target.getTexture().getResource()->getImage(), .size = presentation.target.getSize()});
        drawImageInto(presentation.target, presentation.surface, presentation.size, presentation.clear, presentation.transparent, "haylen-presentation-pass");
    }
}

// An image covers the largest area of its aspect that fits in the middle of the surface, sampled from its pixels as they are when it fits them one to one, with bars of the clear color around it.
void FrameComposer::drawImageInto(const RenderTarget& image, int surface, math::Vec2 size, math::Color clear, bool transparent, std::string_view label) {
    const math::Color cleared = transparent ? clear.getPremultiplied() : clear.withAlpha(1.0F);
    beginPass({.load = gpu::Device::Load::Clear, .clear = cleared, .label = label, .surface = surface, .colorOnly = true});
    ++state->stats.passes;

    const math::Vec2 pixels = image.getSize();
    const float fit = std::min(size.x / pixels.x, size.y / pixels.y);
    const math::Vec2 shown{std::round(pixels.x * fit), std::round(pixels.y * fit)};
    const math::Rect2D area{std::round((size.x - shown.x) * 0.5F), std::round((size.y - shown.y) * 0.5F), shown.x, shown.y};
    const FramePass pass{.kind = FramePass::Kind::Swapchain, .transparent = transparent, .colorOnly = true, .bounds = {0.0F, 0.0F, size.x, size.y}};
    copy(image, area, pass, false, shown == pixels ? Texture::Filter::Nearest : Texture::Filter::Linear);
    endPass();
}

// The entries of a destination draw by their order and then in the order they began. A stable sort would take a buffer of its own in some standard libraries.
void FrameComposer::compositeEntries(FrameTarget& target) {
    State& current = *state;
    std::vector<std::size_t>& ordered = current.ordered;
    ordered.clear();
    for (std::size_t index = 0; index < current.entries.size(); ++index) {
        const State::Entry& entry = current.entries[index];
        if (entry.order && entry.destination == target.getPass().destination) {
            ordered.push_back(index);
        }
    }

    // clang-format off
    std::ranges::sort(ordered, [&current](std::size_t lhs, std::size_t rhs) {
        const int left = *current.entries[lhs].order;
        const int right = *current.entries[rhs].order;
        return left != right ? left < right : lhs < rhs;
    });
    // clang-format on

    for (const std::size_t index : ordered) {
        addSourcePasses(index, [this, &target](FrameSource& source, std::size_t entry) { source.addCompositePasses(*this, entry, target); });
    }
}

FrameTarget& FrameComposer::addTarget(std::string_view name, RenderGraph::Resource image, const FramePass& pass, math::Color clear) {
    State& current = *state;
    const RenderGraph::Pass cleared = current.graph.addPass(name, [this](const RenderGraph&) { ++state->stats.passes; });
    const RenderGraph::Resource drawn = current.graph.writeColor(cleared, image, {.clear = clear});
    return current.targets.emplace_back(current.graph, drawn, pass);
}

// The entries draw into the first color of the image, whose clear color is premultiplied by its alpha, like everything drawn into it.
FrameTarget& FrameComposer::addImageTarget(std::string_view name, const RenderTarget& image, bool transparent, math::Color clear, std::size_t destination) {
    const math::Vec2 size = image.getSize();
    const FramePass pass{.kind = FramePass::Kind::Image, .transparent = transparent, .destination = destination, .color = image.getTexture().getFormat(), .samples = image.getOptions().sampleCount, .bounds = {0.0F, 0.0F, size.x, size.y}};
    return addTarget(name, state->graph.importTarget(name, image), pass, clear);
}

// Copies the whole image into an area of the open pass with the copy of the filter program, replacing what lies there or over it with colors premultiplied by their alpha, which a swapchain of Display P3 and standard range takes as encoded colors of that space.
void FrameComposer::copy(const RenderTarget& image, const math::Rect2D& area, const FramePass& pass, bool over, Texture::Filter filter) {
    State& current = *state;
    gpu::Device& gpu = current.device.getGpu();
    gpu.applyViewport(area);
    gpu.applyScissor(pass.bounds);
    gpu.applyPipeline(getCopyPipeline(pass, over));

    gpu::Device::Bindings bindings;
    bindings.textures[State::kSourceImage] = image.getTexture().getResource()->getImage();
    bindings.samplers[0] = current.device.getSampler({.filter = filter});
    gpu.applyBindings(bindings);

    const gpu::SurfaceTurn::Matrix turned = gpu::SurfaceTurn::turnClip(State::kIdentity, gpu.getPassTurns());
    const State::TurnParams turn{.turn = {turned[0], turned[1], turned[4], turned[5]}};
    const bool converts = current.convertsToDisplayP3 && pass.kind == FramePass::Kind::Swapchain;
    const State::CopyParams params{.settings = {State::kCopyMode, converts ? State::kToDisplayP3 : 0.0F, 0.0F, 0.0F}};
    gpu.applyUniforms(State::kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.applyUniforms(State::kCopyBlock, std::as_bytes(std::span(&params, 1)));
    gpu.draw(0, 3, 1);
    ++current.stats.drawCalls;
}

// The pipelines of the copy live with the filter program, one for each kind of swapchain, with its depth or its color alone, and each blend, and the program is made the first time a frame needs it.
gpu::Device::Pipeline FrameComposer::getCopyPipeline(const FramePass& pass, bool over) {
    State& current = *state;
    if (!current.filter) {
        current.filter = Shader::parse(core::EmbeddedFiles::getFilterShader());
        current.filter->prepare(current.device);
    }

    const std::uint64_t key = (pass.colorOnly ? 4U : 0U) | (pass.transparent ? 2U : 0U) | (over ? 1U : 0U);
    if (const gpu::Device::Pipeline found = current.filter->findPipeline(key); found.isValid()) {
        return found;
    }

    using Factor = gpu::Device::BlendFactor;
    gpu::Device::ColorTarget color{.writeMask = pass.transparent ? gpu::Device::ColorMask::All : gpu::Device::ColorMask::Rgb};
    if (over) {
        color.blend = {.enabled = true, .sourceColor = Factor::One, .destinationColor = Factor::OneMinusSourceAlpha, .sourceAlpha = Factor::One, .destinationAlpha = Factor::OneMinusSourceAlpha};
    }

    const Shader::Program& program = current.filter->getProgram(current.device, "filter");
    GpuObject<gpu::Device::Pipeline> made = current.device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .swapchain = true, .colorOnly = pass.colorOnly, .label = "haylen-composer-copy"});
    return current.filter->keepPipeline(key, std::move(made));
}

void FrameComposer::finishWork() noexcept {
    dropJoined();
    dropWork();
}

// A frame that joined this one and still waits never rendered, since the GPU device was lost before.
void FrameComposer::dropJoined() noexcept {
    State& current = *state;
    while (!current.joined.empty()) {
        FrameComposer* inner = current.joined.back();
        current.joined.pop_back();
        inner->dropFrame();
    }

    current.progress = {};
    current.waiting = false;
    current.working = false;
}

void FrameComposer::finishFrame() noexcept {
    finishWork();
    endSources();
}

// Every source drops the frame, and the composer keeps only what lives between frames.
void FrameComposer::endSources() noexcept {
    State& current = *state;
    visitSources([](FrameSource& source) { source.endFrame(); });
    std::erase(current.sources, nullptr);
    current.entries.clear();
    current.captures.clear();
    current.openCaptures.clear();
    current.closedCaptures.clear();
    current.presentations.clear();
    current.imageWrites.clear();
    current.cutsWindow = false;
}

} // namespace haylen::graphics
