#include "3d/graphics/DebugLineDrawer3D.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/3d/graphics/DebugShapes3D.hpp"
#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

void DebugLineDrawer3D::uploadDebugLines() {
    debugLines.begin();
    for (std::size_t index = 0; index < shared.viewCount; ++index) {
        gatherDebugLines(shared.views[index]);
    }

    debugLines.upload(shared.device);
}

// The lines of the debug drawing of the view draw over its image and its outlines in its destination, through its camera without jitter, so they hold still while its antialiasing moves the view, and each eye of a pair that draws in one pass of two views tests its layer of the depth that the first eye drew.
void DebugLineDrawer3D::drawDebugLines(const ViewState3D& view, const graphics::FramePass& pass, const math::Rect2D& clip) {
    if (!debugShader) {
        debugShader = shared.shaders.get("debug3d");
    }

    const ViewState3D& drawn = view.eyeLayer == 1 ? shared.views[*view.partner] : view;
    const DebugLines3D::Edge edge{
        .pass = pass,
        .area = view.area,
        .clip = clip,
        .viewMatrix = view.viewMatrix,
        .projection = view.steadyProjection,
        .pixelsPerPoint = shared.pixelsPerPoint,
        .depth = view.debugTests ? drawn.surfaceDepths[drawn.depthIndex].get() : gpu::Device::Image{},
        .reconstruction = shared.makeReconstruction(view),
        .lines = static_cast<float>(view.lines),
        .parity = static_cast<float>(view.parity),
        .toOutput = ViewState3D::getOutputSpace(view.camera.outputColorSpace).toOutput,
        .encodes = view.camera.outputColorSpace != graphics::Texture::ColorSpace::Linear,
        .channels = view.channels,
        .layer = view.eyeLayer,
    };
    debugLines.draw(shared.device, *debugShader, edge, view.debugFirst, view.debugCount);
    ++shared.stats.drawCalls;
}

void DebugLineDrawer3D::drawLights(DebugDraw3D& draw) {
    const std::shared_ptr<const RenderWorld3D> world = draw.getWorld();
    if (!world) {
        return;
    }

    for (const lighting3d::Light3D& light : world->getLights()) {
        if (light.visible) {
            DebugShapes3D::drawLight(draw, light, {light.color.r, light.color.g, light.color.b, 1.0F}, {});
        }
    }
}

void DebugLineDrawer3D::drawBounds(DebugDraw3D& draw) {
    const std::shared_ptr<const RenderWorld3D> world = draw.getWorld();
    if (!world) {
        return;
    }

    const RenderWorld3D::Instances instances = world->getInstances();
    for (std::size_t place = 0; place < instances.meshes.size(); ++place) {
        if (instances.visible[place] != 0) {
            DebugShapes3D::drawBounds(draw, *world, {.slot = instances.slots[place], .generation = instances.generations[instances.slots[place]]}, kBoundsColor, {});
        }
    }
}

void DebugLineDrawer3D::markShadows(const DebugDraw3D& draw) {
    for (std::size_t index = 0; index < shared.viewCount; ++index) {
        if (shared.views[index].debug.get() == &draw) {
            shared.views[index].showsShadows = true;
        }
    }
}

// The volume of a tile is what its projection sees, the cube of clip space with the range of depth of the device. The cascades follow the camera of the view that they shade, which stands inside them, so they show as the tint of the surfaces that take each one.
void DebugLineDrawer3D::gatherDebugLines(ViewState3D& view) {
    const ShadowPlanner3D::Plan& plan = shared.views[view.leader].shadows;
    if (view.showsShadows) {
        const math::Mat4 fromUnit = math::Mat4::depthRangeConversion(math::Mat4::DepthRange::ZeroToOne, shared.depth.depthRange);
        const std::span<const ShadowCache3D::Entry> entries = shadowCache.getEntries();
        for (const ShadowPlanner3D::Request& request : plan.requests) {
            if (request.entry) {
                const math::Mat4& projection = entries[shadowCache.getPlaced(*request.entry)].tile.viewProjection;
                view.debug->drawBox({{-1.0F, -1.0F, 0.0F}, {1.0F, 1.0F, 1.0F}}, projection.getInverse() * fromUnit, kShadowVolumeColor, {});
            }
        }
    }

    const std::span<const DebugDraw3D::Line> lines = view.debug->getLines();
    view.debugFirst = debugLines.add(lines);
    view.debugCount = lines.size();
    if (!view.showsShadows) {
        return;
    }

    float nearest = 0.0F;
    for (std::size_t cascade = 0; cascade < plan.cascadeCount; ++cascade) {
        const float farthest = plan.block.splits[cascade];
        debugLines.addBand(nearest, farthest, kCascadeColors[cascade]);
        nearest = farthest;
    }

    view.debugCount += plan.cascadeCount;
}

// A view whose lines test their depth keeps the depth of its surfaces in a G-buffer, where the device samples the depth images of the views and the app keeps the variants of the surfaces that draw a G-buffer.
void DebugLineDrawer3D::prepareDebug(ViewState3D& view) {
    view.debugTests = false;
    shared.degradations.add(Degradation3D::Kind::DebugDrawings, view.debug->isFull() ? 1 : 0, "A 3D view drew more lines or labels of debug drawings than a frame keeps, so it left the rest out. Draw less in the drawers of the debug drawings.");

    const std::span<const DebugDraw3D::Line> lines = view.debug->getLines();
    if (!view.showsShadows && std::ranges::none_of(lines, [](const DebugDraw3D::Line& line) { return line.style.depthTest; })) {
        return;
    }

    constexpr std::array<std::string_view, 1> kGBuffer{"gbuffer"};
    const bool samples = shared.deviceSupport.samplesDepth();
    const bool kept = !shared.shaders.getFeatures().findMissing(kGBuffer).has_value();
    if (samples && kept) {
        view.debugTests = true;
        return;
    }

    shared.degradations.add(Degradation3D::Kind::DebugDepth, 1, samples ? "The app leaves out both \"screenEffects\" and \"transmission\" in \"graphics3d.features\" of \"haylen.json\", which keep the depth of the surfaces of 3D views, so the lines of the debug drawings of 3D draw over every surface. Add one of them to hide the lines behind surfaces." : "This device samples no depth image of 3D views, so the lines of the debug drawings of 3D draw over every surface.");
}

void DebugLineDrawer3D::DebugDrawerEntry::disconnect() {
    if (state == nullptr) {
        return;
    }

    DebugLineDrawer3D& owning = *std::exchange(state, nullptr);
    if (handle != 0 && owning.drawings.isPresent()) {
        owning.drawings.remove(std::exchange(handle, 0));
    }

    std::erase_if(owning.debugDrawers, [this](const std::shared_ptr<DebugDrawerEntry>& entry) { return entry.get() == this; });
}

// The drawings of the debug plugin hand every drawer each drawing they fill, so the drawer draws only into the drawing of the view of its renderer that they fill now.
void DebugLineDrawer3D::DebugDrawerEntry::draw(debug::DebugDrawClient target) {
    if (state == nullptr || blocked || owner.isEnded() || state->filling == nullptr) {
        return;
    }

    DebugDraw3D& filled = *state->filling;
    if (target.getObject().self != static_cast<void*>(static_cast<debug::DebugDrawProvider*>(&filled))) {
        return;
    }

    const std::shared_ptr<DebugDrawerEntry> alive = shared_from_this();
    drawer(filled);
}

void DebugLineDrawer3D::removeDebugDrawers() {
    leaveDrawings();
    for (const std::shared_ptr<DebugDrawerEntry>& entry : debugDrawers) {
        entry->state = nullptr;
    }

    debugDrawers.clear();
}

void DebugLineDrawer3D::leaveDrawings() {
    if (drawersOwner != 0) {
        owners.end(std::exchange(drawersOwner, 0));
    }

    for (const std::shared_ptr<DebugDrawerEntry>& entry : debugDrawers) {
        entry->handle = 0;
    }
}

core::Connection DebugLineDrawer3D::addDebugDrawer(std::string name, Renderer3D::DebugDrawer drawer, core::Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("A debug drawing of 3D views needs a name, such as \"navigation3d\".");
    }

    if (!drawer) {
        throw std::invalid_argument(std::format("The debug drawing of 3D views \"{}\" needs a drawer.", name));
    }

    auto entry = std::make_shared<DebugDrawerEntry>();
    entry->state = this;
    entry->name = std::move(name);
    entry->drawer = std::move(drawer);
    entry->owner = std::move(owner);
    if (drawersOwner != 0) {
        entry->handle = drawings.add(entry->name, entry->getClient(), drawersOwner);
    }

    debugDrawers.push_back(entry);
    return core::Connection(std::weak_ptr<core::Connection::Link>(entry));
}

// The drawers leave the drawings they joined and join the new ones.
void DebugLineDrawer3D::setDrawings(debug::DrawingsClient value, core::LifetimesClient lifetimes) {
    leaveDrawings();
    drawings = value;
    owners = lifetimes;
    if (!drawings.isPresent()) {
        return;
    }

    drawersOwner = owners.create({.parent = 0, .next = nullptr});
    for (const std::shared_ptr<DebugDrawerEntry>& entry : debugDrawers) {
        entry->handle = drawings.add(entry->name, entry->getClient(), drawersOwner);
    }
}

// A drawer whose owner ended leaves the drawings before they fill the views of the frame, and a capture draws no debug drawing.
void DebugLineDrawer3D::fillDrawings(const Renderer3D::DebugDrawer& mark, const DebugDraw3D& drawn) {
    // clang-format off
    std::erase_if(debugDrawers, [this](const std::shared_ptr<DebugDrawerEntry>& entry) {
        if (!entry->owner.isEnded()) {
            return false;
        }

        if (entry->handle != 0 && drawings.isPresent()) {
            drawings.remove(std::exchange(entry->handle, 0));
        }

        entry->state = nullptr;
        return true;
    });
    // clang-format on

    for (std::size_t index = 0; index < shared.viewCount; ++index) {
        ViewState3D& view = shared.views[index];
        if (view.capture != 0) {
            continue;
        }

        view.debug->append(drawn);
        if (!drawings.isPresent()) {
            continue;
        }

        filling = view.debug.get();
        try {
            drawings.draw(view.debug->getClient());
            if (mark) {
                mark(*view.debug);
            }
        } catch (...) {
            filling = nullptr;
            throw;
        }

        filling = nullptr;
        postDebugLabels(view);
    }
}

// The labels of a view on the screen go to the drawings at the point of the screen where the camera without jitter sees them, in design units, unless they lie behind the camera or outside the view.
void DebugLineDrawer3D::postDebugLabels(const ViewState3D& view) {
    const std::span<const DebugDraw3D::Label> labels = view.debug->getLabels();
    if (!view.onScreen || labels.empty()) {
        return;
    }

    const math::Mat4 viewProjection = view.steadyProjection * view.viewMatrix;
    const graphics::Viewport& viewport = shared.composer.getViewport();
    for (const DebugDraw3D::Label& label : labels) {
        const math::Vec4 clip = viewProjection * math::Vec4{label.position.x, label.position.y, label.position.z, 1.0F};
        if (!(clip.w > 0.0F)) {
            continue;
        }

        const float x = clip.x / clip.w;
        const float y = clip.y / clip.w;
        if (std::fabs(x) > 1.0F || std::fabs(y) > 1.0F) {
            continue;
        }

        const math::Vec2 pixel{view.area.x + (x * 0.5F + 0.5F) * view.area.width, view.area.y + (0.5F - y * 0.5F) * view.area.height};
        drawings.drawLabel(viewport.toDesign(pixel), view.debug->getText(label), label.style.size, label.color);
    }
}

} // namespace haylen::graphics3d
