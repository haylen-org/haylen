#include "haylen/graphics/RenderGraph.hpp"

#include <algorithm>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "gpu/ImageInfo.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"

namespace haylen::graphics {

RenderGraph::RenderGraph(Device& graphicsDevice) : device(graphicsDevice) {}

RenderGraph::~RenderGraph() = default;

void RenderGraph::clear() noexcept {
    images.clear();
    versions.clear();
    passes.clear();
    reads.clear();
    edges.clear();
    order.clear();
    devicePassCount = 0;
    compiled = false;
}

RenderGraph::Resource RenderGraph::createImage(std::string_view name, const ImageDesc& desc) {
    if (desc.width < 1 || desc.height < 1) {
        throw std::invalid_argument(std::format("The image \"{}\" of the render graph needs a width and a height of 1 pixel or more.", name));
    }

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
    return resource;
}

RenderGraph::Pass RenderGraph::addPass(std::string_view name, Execute execute) {
    passes.push_back({.name = name, .execute = std::move(execute)});
    return {static_cast<std::uint32_t>(passes.size() - 1)};
}

void RenderGraph::read(Pass pass, Resource resource) {
    static_cast<void>(getPass(pass));
    static_cast<void>(getVersion(resource));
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

// Each version is drawn over once, so every version that a pass names has one writer, and all the attachments of a pass share one size.
RenderGraph::Resource RenderGraph::write(Pass pass, Resource resource, const Attachment& attachment, bool depth) {
    GraphPass& target = getPass(pass);
    const Version& over = getVersion(resource);
    const GraphImage& image = images[over.image];
    if (over.next != kNone) {
        throw std::invalid_argument(std::format("The pass \"{}\" of the render graph draws over a version of the image \"{}\" that the pass \"{}\" already draws over. Draw over the version that pass returns.", target.name, image.name, passes[versions[over.next].writer].name));
    }

    if (gpu::ImageInfo::isDepth(image.desc.format) != depth) {
        throw std::invalid_argument(std::format("The pass \"{}\" of the render graph draws into the image \"{}\" as {}, whose format is {}.", target.name, image.name, depth ? "its depth" : "a color", depth ? "a color" : "a depth"));
    }

    if (depth ? target.depth.version != kNone : target.colorCount == kMaxColors) {
        throw std::invalid_argument(std::format("The pass \"{}\" of the render graph draws into more than one depth or more than {} colors.", target.name, kMaxColors));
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
    findDevicePasses();
    findLifetimes();
    placeImages();
    compiled = true;
}

// A pass waits for the writer of every version it reads, and the pass that draws over a version waits for every pass that reads it or draws it, since the versions of an image share its memory.
void RenderGraph::findEdges() {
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

// Passes run in the order they were added wherever what they read allows it, so a graph that adds its passes in a working order keeps that order.
void RenderGraph::sortPasses() {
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

// The passes that draw the last version of an imported image stay, with every pass whose drawing reaches them, and the order keeps only them.
void RenderGraph::cullPasses() {
    for (GraphPass& pass : passes) {
        pass.alive = false;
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

        for (const Edge& edge : edges) {
            if (edge.data && edge.to == *step) {
                passes[edge.from].alive = true;
            }
        }
    }

    std::erase_if(order, [this](std::uint32_t pass) { return !passes[pass].alive; });
}

// A pass runs in the pass of the device before it when it draws into the same images without clearing them and samples none of them.
void RenderGraph::findDevicePasses() {
    devicePassCount = 0;
    const GraphPass* previous = nullptr;
    for (const std::uint32_t index : order) {
        GraphPass& pass = passes[index];
        if (previous == nullptr || !canMerge(*previous, pass)) {
            ++devicePassCount;
        }

        pass.devicePass = devicePassCount - 1;
        previous = &pass;
    }
}

bool RenderGraph::canMerge(const GraphPass& previous, const GraphPass& next) const {
    if (previous.colorCount != next.colorCount || (previous.depth.version == kNone) != (next.depth.version == kNone)) {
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
    for (const Read& use : reads) {
        if (use.pass != index) {
            continue;
        }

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

    for (const std::uint32_t index : order) {
        const GraphPass& pass = passes[index];
        for (std::size_t slot = 0; slot <= pass.colorCount; ++slot) {
            const Write& made = slot < pass.colorCount ? pass.colors[slot] : pass.depth;
            if (made.version != kNone) {
                useImage(made.version, pass.devicePass, false);
            }
        }
    }

    for (const Read& use : reads) {
        if (passes[use.pass].alive) {
            useImage(use.version, passes[use.pass].devicePass, true);
        }
    }
}

void RenderGraph::useImage(std::uint32_t version, std::uint32_t devicePass, bool sampled) {
    GraphImage& image = images[getImageOf(version)];
    image.firstUse = std::min(image.firstUse, devicePass);
    image.lastUse = std::max(image.lastUse, devicePass);
    image.sampled = image.sampled || sampled;
}

// The images that the graph makes take the images of the device in the order of their first use, each one an image of its size and format that no image uses past that point, so images whose lives do not overlap share one. An image that lives inside one pass of the device and that nothing samples takes an image that keeps nothing past its pass, which a tile GPU holds in its tiles. An image of the device that a frame left unused goes once the next one compiles.
void RenderGraph::placeImages() {
    std::erase_if(deviceImages, [](const DeviceImage& kept) { return !kept.used; });
    for (DeviceImage& kept : deviceImages) {
        kept.used = false;
        kept.busyUntil = kNone;
    }

    for (std::uint32_t devicePass = 0; devicePass < devicePassCount; ++devicePass) {
        for (GraphImage& image : images) {
            if (image.imported || image.firstUse != devicePass) {
                continue;
            }

            const bool memoryless = !image.sampled && image.firstUse == image.lastUse;
            const auto spare = std::ranges::find_if(deviceImages, [&image, memoryless](const DeviceImage& kept) { return kept.desc == image.desc && kept.memoryless == memoryless && (kept.busyUntil == kNone || kept.busyUntil < image.firstUse); });
            if (spare == deviceImages.end()) {
                const gpu::Device::ImageKind kind = gpu::ImageInfo::isDepth(image.desc.format) ? gpu::Device::ImageKind::DepthStencil : gpu::Device::ImageKind::RenderTarget;
                const gpu::Device::Image made = device.getGpu().makeImage({.width = image.desc.width, .height = image.desc.height, .format = image.desc.format, .kind = kind, .transient = memoryless, .label = image.name});
                deviceImages.push_back({.desc = image.desc, .memoryless = memoryless, .image = device.own(made)});
                image.deviceImage = static_cast<std::uint32_t>(deviceImages.size() - 1);
            } else {
                image.deviceImage = static_cast<std::uint32_t>(spare - deviceImages.begin());
            }

            DeviceImage& taken = deviceImages[image.deviceImage];
            taken.used = true;
            taken.busyUntil = image.lastUse;
        }
    }
}

void RenderGraph::execute(FrameComposer& composer) {
    if (!compiled) {
        throw std::logic_error("The render graph runs only once it compiled. Call \"compile\" first.");
    }

    std::size_t first = 0;
    while (first < order.size()) {
        const std::uint32_t devicePass = passes[order[first]].devicePass;
        std::size_t end = first + 1;
        while (end < order.size() && passes[order[end]].devicePass == devicePass) {
            ++end;
        }

        runDevicePass(composer, first, end);
        first = end;
    }
}

// The pass of the device begins with the loads of its first pass and ends with the stores of its last one, which keep only a version that a later pass reads or the last version of an imported image.
void RenderGraph::runDevicePass(FrameComposer& composer, std::size_t first, std::size_t end) {
    const GraphPass& opening = passes[order[first]];
    const GraphPass& closing = passes[order[end - 1]];
    std::array<gpu::Device::ColorAttachment, kMaxColors> colors{};
    for (std::size_t slot = 0; slot < opening.colorCount; ++slot) {
        const Write& begins = opening.colors[slot];
        const std::uint32_t ends = closing.colors[slot].version;
        colors[slot] = {.image = getImage({begins.version}), .load = begins.attachment.load, .store = getStore(ends, opening.devicePass), .clear = begins.attachment.clear};
    }

    std::optional<gpu::Device::DepthStencilAttachment> depth;
    if (opening.depth.version != kNone) {
        const Attachment& begins = opening.depth.attachment;
        const gpu::Device::Store store = getStore(closing.depth.version, opening.devicePass);
        depth = gpu::Device::DepthStencilAttachment{.image = getImage({opening.depth.version}), .depthLoad = begins.load, .depthStore = store, .clearDepth = begins.clearDepth, .stencilLoad = begins.load, .stencilStore = store, .clearStencil = begins.clearStencil};
    }

    composer.beginPass({.colors = std::span(colors.data(), opening.colorCount), .depthStencil = depth, .label = opening.name});
    for (std::size_t place = first; place < end; ++place) {
        GraphPass& pass = passes[order[place]];
        composer.pushDebugGroup(pass.name);
        pass.execute(*this);
        composer.popDebugGroup();
    }

    composer.endPass();
}

gpu::Device::Store RenderGraph::getStore(std::uint32_t version, std::uint32_t devicePass) const {
    const GraphImage& image = images[getImageOf(version)];
    if (image.imported && image.last == version) {
        return gpu::Device::Store::Store;
    }

    for (const Read& use : reads) {
        if (use.version == version && passes[use.pass].alive) {
            return gpu::Device::Store::Store;
        }
    }

    const std::uint32_t next = versions[version].next;
    if (next == kNone) {
        return gpu::Device::Store::Discard;
    }

    const GraphPass& writer = passes[versions[next].writer];
    const bool keeps = writer.alive && writer.devicePass != devicePass && std::ranges::any_of(std::span(writer.colors.data(), writer.colorCount), [next](const Write& made) { return made.version == next && made.attachment.load == gpu::Device::Load::Keep; });
    const bool keepsDepth = writer.alive && writer.devicePass != devicePass && writer.depth.version == next && writer.depth.attachment.load == gpu::Device::Load::Keep;
    return keeps || keepsDepth ? gpu::Device::Store::Store : gpu::Device::Store::Discard;
}

gpu::Device::Image RenderGraph::getImage(Resource resource) const {
    if (!compiled) {
        throw std::logic_error("The images of the render graph exist only once it compiled.");
    }

    const GraphImage& image = images[getVersion(resource).image];
    if (image.imported) {
        return image.importedImage;
    }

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
        description.passes.push_back({.name = std::string(pass.name), .devicePass = pass.alive ? std::optional<std::size_t>(pass.devicePass) : std::nullopt});
    }

    for (const GraphImage& image : images) {
        const bool placed = image.deviceImage != kNone;
        description.images.push_back({.name = std::string(image.name), .desc = image.desc, .imported = image.imported, .memoryless = placed && deviceImages[image.deviceImage].memoryless, .deviceImage = placed ? std::optional<std::size_t>(image.deviceImage) : std::nullopt});
        if (!image.imported && image.firstUse != kNone) {
            description.imageBytes += gpu::ImageInfo::getRegionBytes(image.desc.format, image.desc.width, image.desc.height);
        }
    }

    for (const DeviceImage& kept : deviceImages) {
        if (kept.used) {
            ++description.deviceImages;
            description.deviceImageBytes += gpu::ImageInfo::getRegionBytes(kept.desc.format, kept.desc.width, kept.desc.height);
        }
    }

    description.devicePasses = devicePassCount;
    return description;
}

} // namespace haylen::graphics
