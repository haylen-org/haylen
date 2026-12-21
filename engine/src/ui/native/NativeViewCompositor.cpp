#include "ui/native/NativeViewCompositor.hpp"

#include <algorithm>
#include <span>
#include <string>
#include <utility>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/ExternalTexture.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/platform/PlatformPlugin.hpp"
#include "haylen/platform/PluginStreams.hpp"
#include "haylen/platform/VideoStream.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/DisplayList.hpp"
#include "haylen/ui/NodeTable.hpp"

namespace haylen::ui {

NativeViewCompositor::NativeViewCompositor(core::Engine& owner, platform::NativeViewsClient service) noexcept : engine(owner), views(service), logsCovers(owner.getDevelopmentSession() != nullptr) {}

std::shared_ptr<PlatformView> NativeViewCompositor::create(PlatformView::Request request, std::string_view params) {
    const std::uint64_t id = nextId++;
    return PlatformView::create(views, id, std::move(request), params);
}

std::optional<graphics::Texture> NativeViewCompositor::findPicture(std::string_view plugin, std::string_view stream) {
    if (stream.empty()) {
        return std::nullopt;
    }

    platform::PlatformPlugin& platform = engine.getService<platform::PlatformPlugin>();
    const std::shared_ptr<platform::VideoStream> found = platform.getStreams().findVideo(plugin, stream);
    if (found == nullptr) {
        return std::nullopt;
    }

    platform.watch(engine, found);
    return found->getExternalTexture()->getTexture(engine.getGraphics());
}

void NativeViewCompositor::beginFrame() noexcept {
    lists.clear();
    placed.clear();
}

void NativeViewCompositor::noteList(const DisplayList& list, const NodeTable* table) {
    lists.push_back({.list = &list, .table = table});
}

// A GUI draws into its own list, which it noted as it began, so the view lies among the nodes of that list and under the lists noted after it.
void NativeViewCompositor::place(const std::shared_ptr<PlatformView>& view, const Component& node, const DisplayList& list, const Placement& placement) {
    const auto noted = std::ranges::find(lists, &list, &Noted::list);
    if (noted == lists.end()) {
        return;
    }

    placed.push_back({.view = view, .node = &node, .placement = placement, .list = static_cast<std::size_t>(noted - lists.begin())});
}

// The lists belong to the GUIs that drew this frame, so the views read them before any GUI changes again.
void NativeViewCompositor::publish(const Mapping& value) {
    mapping = value;
    for (const Placed& entry : placed) {
        const std::shared_ptr<PlatformView> view = entry.view.lock();
        if (view == nullptr || view->hasFailed()) {
            continue;
        }

        platform::NativeViewClient::Frame frame = makeFrame(entry.placement);
        touchRegions.clear();
        if (frame.visible && !entry.placement.picture) {
            collectCovers(entry);
        }

        frame.touchRegions = touchRegions;
        view->update(frame);
    }

    lists.clear();
    placed.clear();
}

math::Vec2 NativeViewCompositor::toUnits(math::Vec2 pixels) const noexcept {
    return {pixels.x / mapping.scale.x, pixels.y / mapping.scale.y};
}

math::Rect2D NativeViewCompositor::toPixels(const math::Rect2D& rect) const noexcept {
    const math::Vec2 first = mapping.origin + math::Vec2{rect.getMin().x * mapping.scale.x, rect.getMin().y * mapping.scale.y};
    const math::Vec2 second = mapping.origin + math::Vec2{rect.getMax().x * mapping.scale.x, rect.getMax().y * mapping.scale.y};
    return math::Rect2D::fromMinMax(math::Vec2::min(first, second), math::Vec2::max(first, second));
}

// The transforms of the nodes scale and move the node about the point zero of the UI, which the frame turns into a transform about the origin of the window: a point of the rectangle lands at its scale plus the translation.
platform::NativeViewClient::Frame NativeViewCompositor::makeFrame(const Placement& placement) const {
    const math::Vec2 scale = placement.reshape.scale;
    const math::Vec2 offset = placement.reshape.offset;
    platform::NativeViewClient::Frame frame;
    frame.rect = toPixels(placement.bounds);
    frame.linear = {scale.x, 0.0F, 0.0F, scale.y};
    frame.translation = {mapping.origin.x * (1.0F - scale.x) + mapping.scale.x * offset.x, mapping.origin.y * (1.0F - scale.y) + mapping.scale.y * offset.y};
    frame.opacity = placement.reshape.color.a;
    const float pixels = std::min(mapping.scale.x, mapping.scale.y);
    frame.radii = {placement.radii[0] * pixels, placement.radii[1] * pixels, placement.radii[2] * pixels, placement.radii[3] * pixels};
    if (!placement.clip) {
        return frame;
    }

    frame.clip = toPixels(placement.reshape.apply(*placement.clip));
    const math::Rect2D placedRect = toPixels(placement.reshape.apply(placement.bounds));
    frame.visible = frame.opacity > 0.0F && !placedRect.intersection(frame.clip).isEmpty();
    return frame;
}

void NativeViewCompositor::collectCovers(const Placed& entry) {
    const Noted& own = lists[entry.list];
    const std::span<const DisplayList::Entry> entries = own.list->getEntries();
    const math::Rect2D shown = own.list->getShownRect(entries[entry.placement.entry]);
    for (std::size_t index = entry.placement.entry + 1; index < entries.size(); ++index) {
        if (!isInside(*own.list, index, entry.placement.entry)) {
            addCover(entry, own, index, shown);
        }
    }

    for (std::size_t later = entry.list + 1; later < lists.size(); ++later) {
        const std::size_t count = lists[later].list->getEntries().size();
        for (std::size_t index = 0; index < count; ++index) {
            addCover(entry, lists[later], index, shown);
        }
    }
}

// A node that takes the pointer over the view keeps the part it covers for the GUI, while a node that lets the pointer through leaves it to the view.
void NativeViewCompositor::addCover(const Placed& entry, const Noted& noted, std::size_t index, const math::Rect2D& shown) {
    const DisplayList::Entry& cover = noted.list->getEntries()[index];
    if (cover.ignoresPointer || cover.coverage == PointerCoverage::Pass) {
        return;
    }

    const math::Rect2D covered = noted.list->getShownRect(cover).intersection(shown);
    if (covered.isEmpty()) {
        return;
    }

    if (entry.placement.exclusive) {
        logCover(entry, noted, index);
        return;
    }

    touchRegions.push_back(core::ContractValues::toC(toPixels(covered)));
}

bool NativeViewCompositor::isInside(const DisplayList& list, std::size_t entry, std::size_t outer) noexcept {
    const std::span<const DisplayList::Entry> entries = list.getEntries();
    std::int32_t parent = entries[entry].parent;
    while (parent != DisplayList::kNone) {
        if (static_cast<std::size_t>(parent) == outer) {
            return true;
        }

        parent = entries[static_cast<std::size_t>(parent)].parent;
    }

    return false;
}

// An exclusive view keeps every pointer, so a node over it would take none there, which development logs once for each view.
void NativeViewCompositor::logCover(const Placed& entry, const Noted& noted, std::size_t index) {
    const std::shared_ptr<PlatformView> view = entry.view.lock();
    if (!logsCovers || view == nullptr || std::ranges::find(loggedCovers, view->getId()) != loggedCovers.end()) {
        return;
    }

    loggedCovers.push_back(view->getId());
    const Component* cover = noted.table != nullptr ? noted.table->find(noted.list->getEntries()[index].node) : nullptr;
    core::Log::warning("The view of {} is exclusive, but {} draws over it and takes no pointer there. Move that node off the view or turn \"exclusive\" off.", describe(entry.node), describe(cover));
}

std::string NativeViewCompositor::describe(const Component* node) {
    if (node == nullptr) {
        return "a node";
    }

    if (node->getId().empty()) {
        return "a \"" + std::string(node->getKind()) + "\" node";
    }

    return "the node \"" + node->getId() + "\"";
}

} // namespace haylen::ui
