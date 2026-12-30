#include "haylen/graphics/RenderGraph.hpp"

#include <algorithm>
#include <format>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "gpu/ImageInfo.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics {

RenderGraph::RenderGraph(Device& graphicsDevice) : device(graphicsDevice) {}

RenderGraph::~RenderGraph() = default;

std::size_t RenderGraph::DeviceImage::getBytes() const noexcept {
    return gpu::ImageInfo::getRegionBytes(desc.format, desc.width, desc.height);
}

void RenderGraph::clear() noexcept {
    images.clear();
    versions.clear();
    passes.clear();
    reads.clear();
    groups.clear();
    buildingGroup = kNone;
    edges.clear();
    order.clear();
    devicePassCount = 0;
    runningPass = kNone;
    compiled = false;
}

RenderGraph::Resource RenderGraph::createImage(std::string_view name, const ImageDesc& desc) {
    if (desc.width < 1 || desc.height < 1) {
        throw std::invalid_argument(std::format("The image \"{}\" of the render graph needs a width and a height of 1 pixel or more.", name));
    }

    Device::validateSize(desc.width, desc.height, device.getMaxTextureSize());
    const auto image = static_cast<std::uint32_t>(images.size());
    const auto version = static_cast<std::uint32_t>(versions.size());
    images.push_back({.name = name, .desc = desc, .last = version});
    versions.push_back({.image = image});
    return {version};
}

RenderGraph::Resource RenderGraph::importImage(std::string_view name, gpu::Device::Image image, const ImageDesc& desc) {
    if (!image.isValid()) {
        throw std::invalid_argument(std::format("The image \"{}\" that the render graph imports is no image of the device.", name));
    }

    const Resource resource = createImage(name, desc);
    GraphImage& imported = images.back();
    imported.imported = true;
    imported.importedImage = image;
    imported.attachment = image;
    return resource;
}

RenderGraph::Resource RenderGraph::importTarget(std::string_view name, const RenderTarget& target) {
    if (!target.isValid()) {
        throw std::invalid_argument(std::format("The image \"{}\" that the render graph imports is no valid render target.", name));
    }

    const TextureResource& texture = *target.getTexture().getResource();
    const Resource resource = importImage(name, texture.getImage(), {.width = target.getWidth(), .height = target.getHeight(), .format = target.getTexture().getFormat()});
    images.back().attachment = target.getColorAttachment(0);
    images.back().losesSamples = target.losesSamples();
    return resource;
}

RenderGraph::Resource RenderGraph::importSwapchain(std::string_view name, int width, int height, int surface) {
    const Resource resource = createImage(name, {.width = width, .height = height});
    images.back().imported = true;
    images.back().surface = surface;
    return resource;
}

RenderGraph::Pass RenderGraph::addPass(std::string_view name, Execute execute) {
    passes.push_back({.name = name, .execute = std::move(execute), .group = buildingGroup});
    return {static_cast<std::uint32_t>(passes.size() - 1)};
}

RenderGraph::Pass RenderGraph::addStep(std::string_view name, Execute execute) {
    const Pass step = addPass(name, std::move(execute));
    passes.back().step = true;
    return step;
}

void RenderGraph::pushGroup(std::string_view name) {
    const std::uint32_t depth = buildingGroup == kNone ? 1 : groups[buildingGroup].depth + 1;
    groups.push_back({.name = name, .parent = buildingGroup, .depth = depth});
    buildingGroup = static_cast<std::uint32_t>(groups.size() - 1);
}

void RenderGraph::popGroup() {
    if (buildingGroup == kNone) {
        throw std::logic_error("The \"popGroup\" call of the render graph has no matching \"pushGroup\".");
    }

    buildingGroup = groups[buildingGroup].parent;
}

std::size_t RenderGraph::getPassCount() const noexcept {
    return passes.size();
}

// The functions stay where they are until the graph clears, since one of them may be what drops them.
void RenderGraph::dropFunctions(std::size_t first, std::size_t end) noexcept {
    for (std::size_t index = first; index < std::min(end, passes.size()); ++index) {
        passes[index].silent = true;
    }
}

void RenderGraph::read(Pass pass, Resource resource) {
    const GraphPass& reader = getPass(pass);
    const GraphImage& image = images[getVersion(resource).image];
    if (image.surface) {
        throw std::invalid_argument(std::format("The pass \"{}\" of the render graph samples the swapchain \"{}\", which no pass samples. Draw into an image, sample that image and copy it into the swapchain.", reader.name, image.name));
    }

    reads.push_back({.pass = pass.index, .version = resource.index});
}

RenderGraph::Resource RenderGraph::writeColor(Pass pass, Resource resource) {
    return write(pass, resource, {}, false);
}

RenderGraph::Resource RenderGraph::writeColor(Pass pass, Resource resource, const Attachment& attachment) {
    return write(pass, resource, attachment, false);
}

RenderGraph::Resource RenderGraph::writeDepth(Pass pass, Resource resource) {
    return write(pass, resource, {}, true);
}

RenderGraph::Resource RenderGraph::writeDepth(Pass pass, Resource resource, const Attachment& attachment) {
    return write(pass, resource, attachment, true);
}

RenderGraph::GraphPass& RenderGraph::getPass(Pass pass) {
    if (pass.index >= passes.size()) {
        throw std::invalid_argument("The pass is no pass of the render graph of this frame.");
    }

    return passes[pass.index];
}

const RenderGraph::Version& RenderGraph::getVersion(Resource resource) const {
    if (resource.index >= versions.size()) {
        throw std::invalid_argument("The image is no image of the render graph of this frame.");
    }

    return versions[resource.index];
}

std::uint32_t RenderGraph::getImageOf(std::uint32_t version) const noexcept {
    return versions[version].image;
}

std::span<const RenderGraph::Read> RenderGraph::getReads(std::uint32_t pass) const noexcept {
    const auto found = std::ranges::equal_range(reads, pass, {}, &Read::pass);
    return {found.begin(), found.end()};
}

std::span<const RenderGraph::Edge> RenderGraph::getEdgesInto(std::uint32_t pass) const noexcept {
    const auto found = std::ranges::equal_range(edges, pass, {}, &Edge::to);
    return {found.begin(), found.end()};
}

// Each version is drawn over once, so every version that a pass names has one writer, and all the attachments of a pass share one size.
RenderGraph::Resource RenderGraph::write(Pass pass, Resource resource, const Attachment& attachment, bool depth) {
    GraphPass& target = getPass(pass);
    const Version& over = getVersion(resource);
    const GraphImage& image = images[over.image];
    if (target.step) {
        throw std::invalid_argument(std::format("The step \"{}\" of the render graph draws into the image \"{}\", but a step has no attachments. Draw into the image in a pass.", target.name, image.name));
    }

    if (over.next != kNone) {
        throw std::invalid_argument(std::format("The pass \"{}\" of the render graph draws over a version of the image \"{}\" that the pass \"{}\" already draws over. Draw over the version that pass returns.", target.name, image.name, passes[versions[over.next].writer].name));
    }

    if (gpu::ImageInfo::isDepth(image.desc.format) != depth) {
        throw std::invalid_argument(std::format("The pass \"{}\" of the render graph draws into the image \"{}\" as {}, whose format is {}.", target.name, image.name, depth ? "its depth" : "a color", depth ? "a color" : "a depth"));
    }

    if (depth ? target.depth.version != kNone : target.colorCount == kMaxColors) {
        throw std::invalid_argument(std::format("The pass \"{}\" of the render graph draws into more than one depth or more than {} colors.", target.name, kMaxColors));
    }

    const bool swapchain = image.surface || (target.colorCount > 0 && images[getImageOf(target.colors[0].version)].surface);
    if (swapchain && (depth || target.colorCount > 0 || target.depth.version != kNone)) {
        throw std::invalid_argument(std::format("The pass \"{}\" of the render graph draws into a swapchain and into another image. Draw into the swapchain in a pass of its own.", target.name));
    }

    const Write* first = target.colorCount > 0 ? &target.colors[0] : target.depth.version != kNone ? &target.depth : nullptr;
    if (first != nullptr && images[getImageOf(first->version)].desc.width != image.desc.width) {
        throw std::invalid_argument(std::format("The pass \"{}\" of the render graph draws into images of different sizes. Give every image of a pass the same width and height.", target.name));
    }

    if (first != nullptr && images[getImageOf(first->version)].desc.height != image.desc.height) {
        throw std::invalid_argument(std::format("The pass \"{}\" of the render graph draws into images of different sizes. Give every image of a pass the same width and height.", target.name));
    }

    const auto made = static_cast<std::uint32_t>(versions.size());
    versions[resource.index].next = made;
    versions.push_back({.image = over.image, .writer = pass.index});
    images[versions[resource.index].image].last = made;

    const Write recorded{.version = made, .over = resource.index, .attachment = attachment};
    if (depth) {
        target.depth = recorded;
    } else {
        target.colors[target.colorCount++] = recorded;
    }

    return {made};
}

void RenderGraph::compile() {
    compiled = false;
    findEdges();
    sortPasses();
    cullPasses();
    findRuns();
    findLifetimes();
    placeImages();
    compiled = true;
}

// A pass waits for the writer of every version it reads, and the pass that draws over a version waits for every pass that reads it or draws it, since the versions of an image share its memory.
void RenderGraph::findEdges() {
    std::ranges::sort(reads, {}, &Read::pass);
    edges.clear();
    for (const Read& use : reads) {
        addReadEdges(use.pass, use.version, true);
    }

    for (std::uint32_t index = 0; index < passes.size(); ++index) {
        const GraphPass& pass = passes[index];
        for (std::size_t slot = 0; slot <= pass.colorCount; ++slot) {
            const Write& made = slot < pass.colorCount ? pass.colors[slot] : pass.depth;
            if (made.version == kNone) {
                continue;
            }

            const Version& over = versions[made.over];
            if (made.attachment.load == gpu::Device::Load::Keep) {
                addReadEdges(index, made.over, false);
            } else if (over.writer != kNone) {
                edges.push_back({.from = over.writer, .to = index, .data = false});
            }
        }
    }

    for (const Read& use : reads) {
        const std::uint32_t next = versions[use.version].next;
        if (next != kNone && versions[next].writer != use.pass) {
            edges.push_back({.from = use.pass, .to = versions[next].writer, .data = false});
        }
    }

    std::ranges::sort(edges, {}, &Edge::to);
}

// A version that no pass drew holds nothing unless the graph imported its image, and a pass never samples an image that it draws into.
void RenderGraph::addReadEdges(std::uint32_t reader, std::uint32_t version, bool sampled) {
    const Version& read = versions[version];
    const GraphImage& image = images[read.image];
    if (read.writer == kNone && !image.imported) {
        throw std::logic_error(std::format("The pass \"{}\" of the render graph reads the image \"{}\" before any pass draws into it. Draw into the image in a pass first, or import an image that holds what it reads.", passes[reader].name, image.name));
    }

    const GraphPass& pass = passes[reader];
    for (std::size_t slot = 0; sampled && slot <= pass.colorCount; ++slot) {
        const Write& made = slot < pass.colorCount ? pass.colors[slot] : pass.depth;
        if (made.version != kNone && getImageOf(made.version) == read.image) {
            throw std::logic_error(std::format("The pass \"{}\" of the render graph samples the image \"{}\" that it draws into. Sample a copy of the image, or draw into another one.", pass.name, image.name));
        }
    }

    if (read.writer != kNone) {
        edges.push_back({.from = read.writer, .to = reader, .data = true});
    }
}

// Passes run in the order they were added wherever what they read allows it, so a graph that adds its passes in a working order keeps that order, which one look at the edges tells.
void RenderGraph::sortPasses() {
    if (std::ranges::all_of(edges, [](const Edge& edge) { return edge.from < edge.to; })) {
        order.resize(passes.size());
        std::iota(order.begin(), order.end(), 0U);
        return;
    }

    incoming.assign(passes.size(), 0);
    for (const Edge& edge : edges) {
        ++incoming[edge.to];
    }

    order.clear();
    while (order.size() < passes.size()) {
        const auto ready = std::ranges::find(incoming, 0U);
        if (ready == incoming.end()) {
            refuseCycle();
        }

        const auto next = static_cast<std::uint32_t>(ready - incoming.begin());
        incoming[next] = kNone;
        order.push_back(next);
        for (const Edge& edge : edges) {
            if (edge.from == next) {
                --incoming[edge.to];
            }
        }
    }
}

// Every pass that is left waits for another one that is left, so walking back from any of them along what they wait for comes back to a pass it met.
void RenderGraph::refuseCycle() {
    walk.clear();
    auto pass = static_cast<std::uint32_t>(std::ranges::find_if(incoming, [](std::uint32_t count) { return count != kNone; }) - incoming.begin());
    while (std::ranges::find(walk, pass) == walk.end()) {
        walk.push_back(pass);
        const auto edge = std::ranges::find_if(edges, [this, pass](const Edge& candidate) { return candidate.to == pass && incoming[candidate.from] != kNone; });
        pass = edge->from;
    }

    const auto start = std::ranges::find(walk, pass);
    std::string path;
    for (auto step = walk.rbegin(); step != std::make_reverse_iterator(start); ++step) {
        path += std::format("\"{}\" before ", passes[*step].name);
    }

    path += std::format("\"{}\"", passes[walk.back()].name);
    throw std::logic_error(std::format("The passes of the render graph wait for each other in a cycle: {}. Each pass of the cycle reads or draws over what the next one draws, so draw into a new image to break it.", path));
}

// The steps and the passes that draw the last version of an imported image stay, with every pass whose drawing reaches them, and the order keeps only them.
void RenderGraph::cullPasses() {
    for (GraphPass& pass : passes) {
        pass.alive = pass.step;
    }

    for (const GraphImage& image : images) {
        const std::uint32_t writer = versions[image.last].writer;
        if (image.imported && writer != kNone) {
            passes[writer].alive = true;
        }
    }

    for (auto step = order.rbegin(); step != order.rend(); ++step) {
        if (!passes[*step].alive) {
            continue;
        }

        for (const Edge& edge : getEdgesInto(*step)) {
            passes[edge.from].alive = passes[edge.from].alive || edge.data;
        }
    }

    std::erase_if(order, [this](std::uint32_t pass) { return !passes[pass].alive; });
}

// A pass runs in the pass of the device before it when it draws into the same images without clearing them, samples none of them and stands in the same debug group.
void RenderGraph::findRuns() {
    devicePassCount = 0;
    std::uint32_t runs = 0;
    const GraphPass* previous = nullptr;
    for (const std::uint32_t index : order) {
        GraphPass& pass = passes[index];
        const bool joins = previous != nullptr && !pass.step && !previous->step && canMerge(*previous, pass);
        if (!joins) {
            ++runs;
            devicePassCount += pass.step ? 0 : 1;
        }

        pass.run = runs - 1;
        pass.devicePass = pass.step ? kNone : devicePassCount - 1;
        previous = &pass;
    }
}

bool RenderGraph::canMerge(const GraphPass& previous, const GraphPass& next) const {
    if (previous.group != next.group || previous.colorCount != next.colorCount || (previous.depth.version == kNone) != (next.depth.version == kNone)) {
        return false;
    }

    for (std::size_t slot = 0; slot <= next.colorCount; ++slot) {
        const Write& before = slot < next.colorCount ? previous.colors[slot] : previous.depth;
        const Write& after = slot < next.colorCount ? next.colors[slot] : next.depth;
        if (after.version == kNone) {
            continue;
        }

        if (getImageOf(after.version) != getImageOf(before.version) || after.attachment.load == gpu::Device::Load::Clear) {
            return false;
        }
    }

    const auto index = static_cast<std::uint32_t>(&next - passes.data());
    for (const Read& use : getReads(index)) {
        for (std::size_t slot = 0; slot <= previous.colorCount; ++slot) {
            const Write& drawn = slot < previous.colorCount ? previous.colors[slot] : previous.depth;
            if (drawn.version != kNone && getImageOf(drawn.version) == getImageOf(use.version)) {
                return false;
            }
        }
    }

    return true;
}

void RenderGraph::findLifetimes() {
    for (GraphImage& image : images) {
        image.firstUse = kNone;
        image.lastUse = 0;
        image.sampled = false;
        image.deviceImage = kNone;
    }

    for (Version& version : versions) {
        version.sampled = false;
    }

    for (const std::uint32_t index : order) {
        const GraphPass& pass = passes[index];
        for (const Read& use : getReads(index)) {
            versions[use.version].sampled = true;
            useImage(use.version, pass.run, true);
        }

        for (std::size_t slot = 0; slot <= pass.colorCount; ++slot) {
            const Write& made = slot < pass.colorCount ? pass.colors[slot] : pass.depth;
            if (made.version != kNone) {
                useImage(made.version, pass.run, false);
            }
        }
    }
}

void RenderGraph::useImage(std::uint32_t version, std::uint32_t run, bool sampled) {
    GraphImage& image = images[getImageOf(version)];
    image.firstUse = std::min(image.firstUse, run);
    image.lastUse = std::max(image.lastUse, run);
    image.sampled = image.sampled || sampled;
}

// An image that the last graph left unused waits for a graph that needs one like it, and goes once it waited `kSpareFrames` frames or once the waiting images hold more than `kSpareBytes`, the one that waited longest first.
void RenderGraph::trimDeviceImages() {
    std::size_t waiting = 0;
    for (DeviceImage& kept : deviceImages) {
        kept.unusedFrames = kept.used ? 0 : kept.unusedFrames + 1;
        waiting += kept.used ? 0 : kept.getBytes();
        kept.used = false;
        kept.busyUntil = kNone;
    }

    // clang-format off
    std::erase_if(deviceImages, [&waiting](const DeviceImage& kept) {
        const bool goes = kept.unusedFrames > kSpareFrames;
        waiting -= goes ? kept.getBytes() : 0;
        return goes;
    });
    // clang-format on

    while (waiting > kSpareBytes) {
        const auto oldest = std::ranges::max_element(deviceImages, {}, &DeviceImage::unusedFrames);
        waiting -= oldest->getBytes();
        deviceImages.erase(oldest);
    }
}

// The images of the last graph name the images of the device by their places, which move up as the others leave.
void RenderGraph::releaseSpareImages() {
    std::vector<std::uint32_t> places;
    places.reserve(deviceImages.size());
    std::uint32_t next = 0;
    for (const DeviceImage& kept : deviceImages) {
        places.push_back(next);
        next += kept.used ? 1U : 0U;
    }

    for (GraphImage& image : images) {
        if (image.deviceImage != kNone) {
            image.deviceImage = places[image.deviceImage];
        }
    }

    std::erase_if(deviceImages, [](const DeviceImage& kept) { return !kept.used; });
}

// The images that the graph makes take the images of the device in the order of their first use, each one an image of its size and format that no image uses past that point, so images whose lives do not overlap share one.
void RenderGraph::placeImages() {
    trimDeviceImages();
    placed.clear();
    for (std::uint32_t index = 0; index < images.size(); ++index) {
        if (!images[index].imported && images[index].firstUse != kNone) {
            placed.push_back(index);
        }
    }

    // clang-format off
    std::ranges::sort(placed, [this](std::uint32_t lhs, std::uint32_t rhs) {
        return images[lhs].firstUse != images[rhs].firstUse ? images[lhs].firstUse < images[rhs].firstUse : lhs < rhs;
    });
    // clang-format on

    for (const std::uint32_t index : placed) {
        placeImage(images[index]);
    }
}

// An image that lives inside one run and that nothing samples takes an image that keeps nothing past its pass, which a tile GPU holds in its tiles.
void RenderGraph::placeImage(GraphImage& image) {
    const bool memoryless = !image.sampled && image.firstUse == image.lastUse;
    // clang-format off
    const auto spare = std::ranges::find_if(deviceImages, [&image, memoryless](const DeviceImage& kept) {
        const bool rests = kept.busyUntil == kNone || kept.busyUntil < image.firstUse;
        return rests && kept.memoryless == memoryless && kept.desc == image.desc;
    });
    // clang-format on
    image.deviceImage = static_cast<std::uint32_t>(spare - deviceImages.begin());
    if (spare == deviceImages.end()) {
        const gpu::Device::ImageKind kind = gpu::ImageInfo::isDepth(image.desc.format) ? gpu::Device::ImageKind::DepthStencil : gpu::Device::ImageKind::RenderTarget;
        GpuObject<gpu::Device::Image> made = device.makeImage({.width = image.desc.width, .height = image.desc.height, .format = image.desc.format, .kind = kind, .transient = memoryless, .label = image.name});
        deviceImages.push_back({.desc = image.desc, .memoryless = memoryless, .image = std::move(made)});
    }

    DeviceImage& taken = deviceImages[image.deviceImage];
    taken.used = true;
    taken.busyUntil = image.lastUse;
}

void RenderGraph::execute(FrameComposer& composer) {
    if (!compiled) {
        throw std::logic_error("The render graph runs only once it compiled. Call \"compile\" first.");
    }

    runningGroup = kNone;
    runningPass = kNone;
    std::size_t first = 0;
    while (first < order.size()) {
        const GraphPass& pass = passes[order[first]];
        std::size_t end = first + 1;
        while (end < order.size() && passes[order[end]].run == pass.run) {
            ++end;
        }

        enterGroup(composer, pass.group);
        if (!pass.step) {
            runDevicePass(composer, first, end);
        } else if (!pass.silent) {
            runFunction(order[first]);
        }

        first = end;
    }

    enterGroup(composer, kNone);
}

void RenderGraph::runFunction(std::uint32_t pass) {
    runningPass = pass;
    passes[pass].execute(*this);
    runningPass = kNone;
}

void RenderGraph::enterGroup(FrameComposer& composer, std::uint32_t group) {
    std::uint32_t outer = group;
    while (outer != runningGroup) {
        const std::uint32_t outerDepth = outer == kNone ? 0 : groups[outer].depth;
        const std::uint32_t runningDepth = runningGroup == kNone ? 0 : groups[runningGroup].depth;
        if (runningDepth >= outerDepth) {
            composer.popDebugGroup();
            runningGroup = groups[runningGroup].parent;
        }

        if (outerDepth >= runningDepth) {
            outer = groups[outer].parent;
        }
    }

    openGroups(composer, group, outer);
    runningGroup = group;
}

void RenderGraph::openGroups(FrameComposer& composer, std::uint32_t group, std::uint32_t outer) {
    if (group != outer) {
        openGroups(composer, groups[group].parent, outer);
        composer.pushDebugGroup(groups[group].name);
    }
}

// Every pass after the first of a pass of the device finds the viewport and the scissor as the first one does, whatever the passes before it applied.
void RenderGraph::runDevicePass(FrameComposer& composer, std::size_t first, std::size_t end) {
    const GraphPass& opened = passes[order[first]];
    const Write& attachment = opened.colorCount > 0 ? opened.colors[0] : opened.depth;
    const ImageDesc& desc = images[getImageOf(attachment.version)].desc;
    const math::Rect2D whole{0.0F, 0.0F, static_cast<float>(desc.width), static_cast<float>(desc.height)};
    beginDevicePass(composer, opened, passes[order[end - 1]]);
    for (std::size_t place = first; place < end; ++place) {
        const GraphPass& pass = passes[order[place]];
        opening = place == first;
        if (!opening) {
            device.getGpu().applyViewport(whole);
            device.getGpu().applyScissor(whole);
        }

        if (!pass.silent) {
            composer.pushDebugGroup(pass.name);
            runFunction(order[place]);
            composer.popDebugGroup();
        }
    }

    composer.endPass();
}

// The pass of the device begins with the loads of its first pass and ends with the stores of its last one, which keep only a version that a later pass reads or the last version of an imported image.
void RenderGraph::beginDevicePass(FrameComposer& composer, const GraphPass& opened, const GraphPass& closing) {
    if (opened.colorCount > 0) {
        const Write& begins = opened.colors[0];
        if (const std::optional<int> surface = images[getImageOf(begins.version)].surface) {
            const Attachment& attachment = begins.attachment;
            composer.beginPass({.load = attachment.load, .clear = attachment.clear, .clearDepth = attachment.clearDepth, .clearStencil = attachment.clearStencil, .label = opened.name, .surface = *surface});
            return;
        }
    }

    std::array<gpu::Device::ColorAttachment, kMaxColors> colors{};
    for (std::size_t slot = 0; slot < opened.colorCount; ++slot) {
        const Write& begins = opened.colors[slot];
        const GraphImage& image = images[getImageOf(begins.version)];
        colors[slot] = {.image = getAttachment(begins.version), .load = begins.attachment.load, .store = getStore(closing.colors[slot].version, opened.run), .clear = begins.attachment.clear};
        if (image.attachment.id != image.importedImage.id) {
            colors[slot].resolve = image.importedImage;
        }
    }

    std::optional<gpu::Device::DepthStencilAttachment> depth;
    if (opened.depth.version != kNone) {
        const Attachment& begins = opened.depth.attachment;
        const gpu::Device::Store store = getStore(closing.depth.version, opened.run);
        depth = gpu::Device::DepthStencilAttachment{.image = getAttachment(opened.depth.version), .depthLoad = begins.load, .depthStore = store, .clearDepth = begins.clearDepth, .stencilLoad = begins.load, .stencilStore = store, .clearStencil = begins.clearStencil};
    }

    composer.beginPass({.colors = std::span(colors.data(), opened.colorCount), .depthStencil = depth, .label = opened.name});
}

gpu::Device::Image RenderGraph::getAttachment(std::uint32_t version) const {
    const GraphImage& image = images[getImageOf(version)];
    return image.imported ? image.attachment : getDeviceImage(image);
}

gpu::Device::Store RenderGraph::getStore(std::uint32_t version, std::uint32_t run) const {
    const GraphImage& image = images[getImageOf(version)];
    if (image.losesSamples) {
        return gpu::Device::Store::Discard;
    }

    if ((image.imported && image.last == version) || versions[version].sampled) {
        return gpu::Device::Store::Store;
    }

    const std::uint32_t next = versions[version].next;
    if (next == kNone) {
        return gpu::Device::Store::Discard;
    }

    const GraphPass& writer = passes[versions[next].writer];
    const bool keeps = writer.alive && writer.run != run && std::ranges::any_of(std::span(writer.colors.data(), writer.colorCount), [next](const Write& made) { return made.version == next && made.attachment.load == gpu::Device::Load::Keep; });
    const bool keepsDepth = writer.alive && writer.run != run && writer.depth.version == next && writer.depth.attachment.load == gpu::Device::Load::Keep;
    return keeps || keepsDepth ? gpu::Device::Store::Store : gpu::Device::Store::Discard;
}

bool RenderGraph::opensDevicePass() const noexcept {
    return opening;
}

gpu::Device::Image RenderGraph::getImage(Resource resource) const {
    if (!compiled) {
        throw std::logic_error("The images of the render graph exist only once it compiled.");
    }

    const std::uint32_t index = getVersion(resource).image;
    const GraphImage& image = images[index];
    if (runningPass != kNone && std::ranges::none_of(getReads(runningPass), [this, index](const Read& use) { return getImageOf(use.version) == index; })) {
        throw std::logic_error(std::format("The pass \"{}\" of the render graph samples the image \"{}\" without reading it. Name the version that it samples with \"read\" when you add the pass.", passes[runningPass].name, image.name));
    }

    return image.imported ? image.importedImage : getDeviceImage(image);
}

gpu::Device::Image RenderGraph::getDeviceImage(const GraphImage& image) const {
    if (image.deviceImage == kNone) {
        throw std::logic_error(std::format("The image \"{}\" of the render graph takes no image of the device, since no pass that runs uses it.", image.name));
    }

    return deviceImages[image.deviceImage].image.get();
}

RenderGraph::Description RenderGraph::getDescription() const {
    Description description;
    if (!compiled) {
        return description;
    }

    for (const GraphPass& pass : passes) {
        description.passes.push_back({.name = std::string(pass.name), .devicePass = pass.alive && !pass.step ? std::optional<std::size_t>(pass.devicePass) : std::nullopt, .step = pass.step});
    }

    for (const GraphImage& image : images) {
        const bool made = image.deviceImage != kNone;
        description.images.push_back({.name = std::string(image.name), .desc = image.desc, .imported = image.imported, .memoryless = made && deviceImages[image.deviceImage].memoryless, .deviceImage = made ? std::optional<std::size_t>(image.deviceImage) : std::nullopt});
        if (!image.imported && image.firstUse != kNone) {
            description.imageBytes += gpu::ImageInfo::getRegionBytes(image.desc.format, image.desc.width, image.desc.height);
        }
    }

    for (const DeviceImage& kept : deviceImages) {
        if (kept.used) {
            ++description.deviceImages;
            description.deviceImageBytes += kept.getBytes();
        }
    }

    description.devicePasses = devicePassCount;
    return description;
}

} // namespace haylen::graphics
