#include "debug/FrameInspector.hpp"

#include <cstdint>
#include <format>
#include <optional>
#include <stdexcept>

#include "haylen/core/EnumNames.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::debug {

void FrameInspector::summarize(std::string& value) {
    const std::size_t count = composer.getPasses().size();
    if (count == 0) {
        value = "Empty";
    } else {
        Inspector::appendCount(value, count, "pass", "passes");
    }
}

void FrameInspector::list(std::span<const std::string> path, Inspector::Listing& listing) {
    const std::span<const PassInfo> passes = composer.getPasses();
    Inspector::Writer entries(listing);
    if (path.empty()) {
        const Graph graph = composer.getRenderGraph().getDescription();
        Inspector::appendCount(entries.add(kPasses, kPasses, true).value, passes.size(), "pass", "passes");
        Inspector::appendCount(entries.add(kGraph, kGraph, true).value, graph.passes.size(), "pass", "passes");
        return;
    }

    if (path.front() == kPasses && path.size() == 1) {
        listPasses(passes, entries);
        return;
    }

    if (path.front() == kPasses && path.size() == 2) {
        const std::uint32_t number = Inspector::readIndex(path[1]).value_or(0);
        if (number >= 1 && number <= passes.size()) {
            listPass(passes[number - 1], entries);
            return;
        }
    }

    if (path.front() != kGraph || !listGraph(composer.getRenderGraph().getDescription(), path.subspan(1), entries)) {
        throw std::invalid_argument(std::format("The inspector finds nothing at \"{}.{}\" in the last frame.", kName, Inspector::joinPath(path)));
    }
}

void FrameInspector::set(std::span<const std::string>, std::string_view) {
    throw std::invalid_argument(std::format("The values under \"{}\" show what the last frame did, so the inspector edits none of them.", kName));
}

void FrameInspector::listPasses(std::span<const PassInfo> passes, Inspector::Writer& entries) {
    for (std::size_t place = 0; place < passes.size() && !entries.isFull(); ++place) {
        const PassInfo& pass = passes[place];
        const std::string_view name = pass.label.empty() ? std::string_view(pass.group) : std::string_view(pass.label);
        Inspector::appendText(addPlace(entries, place, pass.compute ? "computePass" : "pass", true).value, name, Inspector::kMaxValueText);
    }
}

// The debug groups come first, since they tell which view and which step of it the pass belongs to.
void FrameInspector::listPass(const PassInfo& pass, Inspector::Writer& entries) {
    addText(entries, "group", pass.group);
    addText(entries, "label", pass.label);
    if (pass.compute) {
        return;
    }

    if (pass.surface) {
        addText(entries, "target", *pass.surface == 0 ? std::string("The window") : std::format("The output {}", *pass.surface));
    } else {
        addText(entries, "target", "Images");
    }

    if (pass.views > 1) {
        addCount(entries, "views", static_cast<std::size_t>(pass.views));
    }

    for (std::size_t color = 0; color < pass.colorCount; ++color) {
        addAttachment(entries, std::format("color{}", color + 1), pass.colors[color]);
    }

    if (pass.depth) {
        addAttachment(entries, "depth", *pass.depth);
    }
}

bool FrameInspector::listGraph(const Graph& graph, std::span<const std::string> keys, Inspector::Writer& entries) {
    if (keys.empty()) {
        Inspector::appendCount(entries.add(kPasses, kPasses, true).value, graph.passes.size(), "pass", "passes");
        Inspector::appendCount(entries.add(kImages, kImages, true).value, graph.images.size(), "image", "images");
        addCount(entries, "devicePasses", graph.devicePasses);
        addCount(entries, "deviceImages", graph.deviceImages);
        addCount(entries, "imageBytes", graph.imageBytes, "bytes");
        addCount(entries, "deviceImageBytes", graph.deviceImageBytes, "bytes");
        return true;
    }

    if (keys.size() == 1 && keys.front() == kPasses) {
        listGraphPasses(graph, entries);
        return true;
    }

    if (keys.front() != kImages || keys.size() > 2) {
        return false;
    }

    if (keys.size() == 1) {
        listGraphImages(graph, entries);
        return true;
    }

    const std::uint32_t number = Inspector::readIndex(keys[1]).value_or(0);
    if (number < 1 || number > graph.images.size()) {
        return false;
    }

    listGraphImage(graph.images[number - 1], entries);
    return true;
}

// A pass whose images nothing reads leaves the frame, which its entry says, since that is what a person who looks for a missing effect needs to find.
void FrameInspector::listGraphPasses(const Graph& graph, Inspector::Writer& entries) {
    for (std::size_t place = 0; place < graph.passes.size() && !entries.isFull(); ++place) {
        const Graph::PassInfo& pass = graph.passes[place];
        const std::string state = pass.devicePass ? std::format("{}, in pass {} of the device", pass.name, *pass.devicePass + 1) : std::format("{}, dropped since nothing reads what it draws", pass.name);
        Inspector::appendText(addPlace(entries, place, "pass", false).value, state, Inspector::kMaxValueText);
    }
}

void FrameInspector::listGraphImages(const Graph& graph, Inspector::Writer& entries) {
    for (std::size_t place = 0; place < graph.images.size() && !entries.isFull(); ++place) {
        Inspector::appendText(addPlace(entries, place, "image", true).value, graph.images[place].name, Inspector::kMaxValueText);
    }
}

void FrameInspector::listGraphImage(const Graph::ImageInfo& image, Inspector::Writer& entries) {
    addText(entries, "name", image.name);
    addText(entries, "size", std::format("{} x {}", image.desc.width, image.desc.height));
    addText(entries, "format", core::EnumNames<gpu::Device::PixelFormat>::name(image.desc.format));
    addFlag(entries, "imported", image.imported);
    addFlag(entries, "memoryless", image.memoryless);
    if (image.deviceImage) {
        addCount(entries, "deviceImage", *image.deviceImage + 1);
    }
}

void FrameInspector::addText(Inspector::Writer& entries, std::string_view key, std::string_view text) {
    Inspector::appendText(entries.add(key, "string", false).value, text, Inspector::kMaxValueText);
}

void FrameInspector::addCount(Inspector::Writer& entries, std::string_view key, std::size_t count, std::string_view unit) {
    Inspector::Entry& entry = entries.add(key, "integer", false);
    Inspector::appendInteger(entry.value, static_cast<std::int64_t>(count));
    entry.metadata.unit = unit;
}

void FrameInspector::addFlag(Inspector::Writer& entries, std::string_view key, bool value) {
    entries.add(key, "boolean", false).value = value ? "true" : "false";
}

void FrameInspector::addAttachment(Inspector::Writer& entries, std::string_view key, const PassInfo::Attachment& attachment) {
    const std::string_view load = core::EnumNames<gpu::Device::Load>::name(attachment.load);
    const std::string_view store = core::EnumNames<gpu::Device::Store>::name(attachment.store);
    addText(entries, key, std::format("{}, {}{}", load, store, attachment.resolves ? ", resolve" : ""));
}

Inspector::Entry& FrameInspector::addPlace(Inspector::Writer& entries, std::size_t place, std::string_view type, bool expandable) {
    std::string key;
    Inspector::appendInteger(key, static_cast<std::int64_t>(place) + 1);
    return entries.add(key, type, expandable);
}

} // namespace haylen::debug
