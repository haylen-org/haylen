#include "ui/SurfacesService.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/Outputs.hpp"
#include "haylen/ui/Ui.hpp"
#include "platform/ContractPen.hpp"

namespace haylen::ui {

template <typename Call> auto SurfacesService::refuseInvalid(Call&& call) {
    try {
        return std::forward<Call>(call)();
    } catch (const std::logic_error& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void SurfacesService::start(core::Engine& owner, graphics::RenderTargetsClient renderTargets) noexcept {
    engine = &owner;
    targets = renderTargets;
}

void SurfacesService::stop() {
    surfaces.clear();
}

HaylenHandle SurfacesService::create(HaylenOwner owner, const SurfacesClient::Options& options) {
    const core::Lifetime lifetime = core::Owners(engine->getKernel()).toLifetime(owner);
    const std::shared_ptr<Surface> surface = refuseInvalid([&] { return ui.createSurface(toOptions(options), lifetime); });
    setLabels(*surface, options.name, options.decorative);
    return surfaces.add({.surface = surface, .made = true}, lifetime);
}

HaylenHandle SurfacesService::createOnOutput(HaylenOwner owner, std::uint32_t output, const SurfacesClient::OutputOptions& options) {
    const std::span<const std::shared_ptr<platform::Output>> outputs = engine->getOutputs().getAll();
    const auto found = std::ranges::find(outputs, output, &platform::Output::getId);
    if (found == outputs.end()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The output {} closed or never opened.", output));
    }

    const core::Lifetime lifetime = core::Owners(engine->getKernel()).toLifetime(owner);
    const std::shared_ptr<Surface> surface = refuseInvalid([&] { return ui.createSurface(*found, lifetime); });
    setLabels(*surface, options.name, options.decorative);
    return surfaces.add({.surface = surface, .made = true}, lifetime);
}

void SurfacesService::reshape(HaylenHandle surface, const SurfacesClient::Options& options) {
    Surface& found = get(surface);
    refuseInvalid([&] { found.reshape(toOptions(options)); });
    setLabels(found, options.name, options.decorative);
}

SurfacesClient::Description SurfacesService::describe(HaylenHandle surface) {
    const Surface& found = get(surface);
    return {.size = found.getPixelSize(), .pixelDensity = found.getPixelDensity(), .safeArea = found.getSafeRect(), .focused = ui.getFocusedSurface() == &found, .visible = found.isVisible()};
}

HaylenInstance SurfacesService::getInstance(HaylenHandle surface) {
    return {.type = engine->getTypes().get<Surface>().getId(), .pointer = &get(surface)};
}

HaylenHandle SurfacesService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    if (instance.pointer == nullptr || instance.type != engine->getTypes().get<Surface>().getId()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no surface of the UI. Pass an object of the registered type \"Surface\", such as one of \"ui.newSurface\".");
    }

    const std::shared_ptr<Surface> surface = static_cast<Surface*>(instance.pointer)->shared_from_this();
    if (surface->isClosed()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, "The surface of the UI closed, so nothing can share it anymore.");
    }

    return surfaces.add({.surface = surface, .made = false}, core::Owners(engine->getKernel()).toLifetime(owner));
}

HaylenHandle SurfacesService::getTarget(HaylenHandle surface, HaylenOwner owner) {
    graphics::RenderTarget target = get(surface).getTarget();
    if (!target.isValid()) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("The surface {} of the UI has no target yet. Ask for it once the surface draws.", surface));
    }

    return targets.fromInstance({.type = engine->getTypes().get<graphics::RenderTarget>().getId(), .pointer = &target}, owner);
}

void SurfacesService::setSharedTarget(HaylenHandle surface, HaylenHandle target) {
    std::optional<graphics::RenderTarget> shared;
    if (target != 0) {
        shared = *static_cast<const graphics::RenderTarget*>(targets.getInstance(target).pointer);
    }

    Surface& found = get(surface);
    refuseInvalid([&] { found.setSharedTarget(shared); });
}

void SurfacesService::show(HaylenHandle surface) {
    get(surface).setVisible(true);
}

void SurfacesService::hide(HaylenHandle surface) {
    get(surface).setVisible(false);
}

void SurfacesService::focus(HaylenHandle surface) {
    ui.setFocusedSurface(surface == 0 ? nullptr : &get(surface));
}

void SurfacesService::setScreenCorners(HaylenHandle surface, std::span<const HaylenVec2> corners) {
    Surface& found = get(surface);
    if (corners.empty()) {
        refuseInvalid([&] { found.setScreenCorners(std::nullopt); });
        return;
    }

    std::array<math::Vec2, 4> places{};
    if (corners.size() != places.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A surface shows on the screen by its 4 corners, not {}. Give the corners of its target from the top left one clockwise.", corners.size()));
    }

    std::ranges::transform(corners, places.begin(), [](const HaylenVec2& corner) { return core::ContractValues::fromC(corner); });
    refuseInvalid([&] { found.setScreenCorners(places); });
}

bool SurfacesService::sendPointer(HaylenHandle surface, const LayerClient::Pointer& pointer) {
    const Surface& found = get(surface);
    const PointerEvent event = toPointer(pointer);
    return refuseInvalid([&] { return ui.pointer(found, event); });
}

void SurfacesService::release(HaylenHandle surface) {
    surfaces.remove(surface, std::format("The surface {} of the UI", surface));
}

Surface& SurfacesService::get(HaylenHandle surface) const {
    const Entry* found = surfaces.find(surface);
    if (found == nullptr || found->surface->isClosed()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The surface {} of the UI closed, was released or its owner ended.", surface));
    }

    return *found->surface;
}

// A side larger than any surface stays larger, so the UI refuses it with its own sentence.
Surface::Options SurfacesService::toOptions(const SurfacesClient::Options& options) {
    constexpr std::uint32_t kMost = std::numeric_limits<int>::max();
    return {
        .width = static_cast<int>(std::min(options.width, kMost)),
        .height = static_cast<int>(std::min(options.height, kMost)),
        .pixelDensity = options.pixelDensity == 0.0F ? 1.0F : options.pixelDensity,
        .safeInsets = {.left = options.safeInsets.left, .top = options.safeInsets.top, .right = options.safeInsets.right, .bottom = options.safeInsets.bottom},
        .clear = options.clearColor,
        .mipmaps = options.mipmaps,
    };
}

// The phases and the devices of the contract have the names of those of the UI.
PointerEvent SurfacesService::toPointer(const LayerClient::Pointer& pointer) {
    using Phases = core::EnumNames<platform::PointerPhase>;
    using Devices = core::EnumNames<platform::PointerDevice>;
    if (!Phases::indexOf(pointer.phase) || !Devices::indexOf(pointer.device)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A pointer of a surface needs a phase, such as \"down\", and a device, such as \"mouse\".");
    }

    const PointerEvent::Kind kind = core::EnumNames<PointerEvent::Kind>::fromName(Phases::name(pointer.phase)).value();
    const PointerEvent::Device device = core::EnumNames<PointerEvent::Device>::fromName(Devices::name(pointer.device)).value();
    return {.id = pointer.id, .kind = kind, .device = device, .position = pointer.position, .scroll = pointer.scroll, .pen = platform::ContractPen::read(pointer.pen), .hovering = pointer.hovering};
}

void SurfacesService::leave(const Entry& entry) noexcept {
    if (entry.made) {
        entry.surface->close();
    }
}

void SurfacesService::setLabels(Surface& surface, std::string_view name, bool decorative) {
    surface.setName(std::string(name));
    surface.setDecorative(decorative);
}

} // namespace haylen::ui
