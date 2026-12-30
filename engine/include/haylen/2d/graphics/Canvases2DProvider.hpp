// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `4cb0a1ace6620c5440f2d2d0f5552aa3520f02e3e6efc069c6c67288e51d5267`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/graphics/Canvases2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::graphics2d {

// The base of an implementation of `haylen.graphics2d.Canvases2D`, whose object fills the table of the contract with the functions of the class.
class Canvases2DProvider {
  public:
    virtual ~Canvases2DProvider() = default;

    Canvases2DProvider(const Canvases2DProvider&) = delete;
    Canvases2DProvider& operator=(const Canvases2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Canvases2DClient getClient() noexcept {
        return Canvases2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Canvases2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Canvases2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Canvases2DClient getInner() const noexcept {
        return Canvases2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void beginScreen(const Canvases2DClient::Canvas& canvas) = 0;
    virtual void beginWorld(const Canvases2DClient::Camera& camera, const Canvases2DClient::Canvas& canvas) = 0;
    virtual void beginTarget(HaylenHandle target, const Canvases2DClient::Canvas& canvas) = 0;
    virtual void beginTargetWorld(HaylenHandle target, const Canvases2DClient::Camera& camera, const Canvases2DClient::Canvas& canvas) = 0;
    virtual void draw(HaylenHandle list) = 0;
    [[nodiscard]] virtual Canvases2DClient::Placement getDefaultPlacement() noexcept {
        if (inner.table != nullptr) {
            return getInner().getDefaultPlacement();
        }
        return {};
    }
    virtual void drawPlaced(HaylenHandle list, const Canvases2DClient::Placement& placement) {
        if (inner.table != nullptr) {
            getInner().drawPlaced(list, placement);
            return;
        }
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The canvases draw a list only in the order that it recorded.");
    }
    virtual void drawLight(const Canvases2DClient::Light& light) = 0;
    virtual void drawOccluder(const Canvases2DClient::Occluder& occluder) = 0;

  protected:
    Canvases2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult beginScreenEntry(void* self, const HaylenGraphics2DCanvases2DCanvas* canvas, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Canvases2DClient::kName, "beginScreen", {{canvas == nullptr ? nullptr : &canvas->header, HAYLEN_GRAPHICS2D_CANVASES2D_CANVAS_TYPE, "haylen.graphics2d.Canvases2D.Canvas"}}}, [&] {
            haylen::core::ContractChain::requireKnown(canvas->header.next, static_cast<Canvases2DProvider*>(self)->getKnownChains(), Canvases2DClient::kName, "beginScreen");
            static_cast<Canvases2DProvider*>(self)->beginScreen(Canvases2DClient::Canvas::fromC(*canvas));
        });
        // clang-format on
    }

    static HaylenResult beginWorldEntry(void* self, const HaylenGraphics2DCanvases2DCamera* camera, const HaylenGraphics2DCanvases2DCanvas* canvas, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Canvases2DClient::kName, "beginWorld", {{camera == nullptr ? nullptr : &camera->header, HAYLEN_GRAPHICS2D_CANVASES2D_CAMERA_TYPE, "haylen.graphics2d.Canvases2D.Camera"}, {canvas == nullptr ? nullptr : &canvas->header, HAYLEN_GRAPHICS2D_CANVASES2D_CANVAS_TYPE, "haylen.graphics2d.Canvases2D.Canvas"}}}, [&] {
            haylen::core::ContractChain::requireKnown(camera->header.next, static_cast<Canvases2DProvider*>(self)->getKnownChains(), Canvases2DClient::kName, "beginWorld");
            haylen::core::ContractChain::requireKnown(canvas->header.next, static_cast<Canvases2DProvider*>(self)->getKnownChains(), Canvases2DClient::kName, "beginWorld");
            static_cast<Canvases2DProvider*>(self)->beginWorld(Canvases2DClient::Camera::fromC(*camera), Canvases2DClient::Canvas::fromC(*canvas));
        });
        // clang-format on
    }

    static HaylenResult beginTargetEntry(void* self, HaylenHandle target, const HaylenGraphics2DCanvases2DCanvas* canvas, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Canvases2DClient::kName, "beginTarget", {{canvas == nullptr ? nullptr : &canvas->header, HAYLEN_GRAPHICS2D_CANVASES2D_CANVAS_TYPE, "haylen.graphics2d.Canvases2D.Canvas"}}}, [&] {
            haylen::core::ContractChain::requireKnown(canvas->header.next, static_cast<Canvases2DProvider*>(self)->getKnownChains(), Canvases2DClient::kName, "beginTarget");
            static_cast<Canvases2DProvider*>(self)->beginTarget(target, Canvases2DClient::Canvas::fromC(*canvas));
        });
        // clang-format on
    }

    static HaylenResult beginTargetWorldEntry(void* self, HaylenHandle target, const HaylenGraphics2DCanvases2DCamera* camera, const HaylenGraphics2DCanvases2DCanvas* canvas, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Canvases2DClient::kName, "beginTargetWorld", {{camera == nullptr ? nullptr : &camera->header, HAYLEN_GRAPHICS2D_CANVASES2D_CAMERA_TYPE, "haylen.graphics2d.Canvases2D.Camera"}, {canvas == nullptr ? nullptr : &canvas->header, HAYLEN_GRAPHICS2D_CANVASES2D_CANVAS_TYPE, "haylen.graphics2d.Canvases2D.Canvas"}}}, [&] {
            haylen::core::ContractChain::requireKnown(camera->header.next, static_cast<Canvases2DProvider*>(self)->getKnownChains(), Canvases2DClient::kName, "beginTargetWorld");
            haylen::core::ContractChain::requireKnown(canvas->header.next, static_cast<Canvases2DProvider*>(self)->getKnownChains(), Canvases2DClient::kName, "beginTargetWorld");
            static_cast<Canvases2DProvider*>(self)->beginTargetWorld(target, Canvases2DClient::Camera::fromC(*camera), Canvases2DClient::Canvas::fromC(*canvas));
        });
        // clang-format on
    }

    static HaylenResult drawEntry(void* self, HaylenHandle list, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Canvases2DClient::kName, "draw", {}}, [&] { static_cast<Canvases2DProvider*>(self)->draw(list); });
    }

    static void getDefaultPlacementEntry(void* self, HaylenGraphics2DCanvases2DPlacement* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Canvases2DClient::kName, "getDefaultPlacement", {}}, [&]() noexcept { *result = Canvases2DClient::Placement::toC(static_cast<Canvases2DProvider*>(self)->getDefaultPlacement()); });
    }

    static HaylenResult drawPlacedEntry(void* self, HaylenHandle list, const HaylenGraphics2DCanvases2DPlacement* placement, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Canvases2DClient::kName, "drawPlaced", {{placement == nullptr ? nullptr : &placement->header, HAYLEN_GRAPHICS2D_CANVASES2D_PLACEMENT_TYPE, "haylen.graphics2d.Canvases2D.Placement"}}}, [&] {
            haylen::core::ContractChain::requireKnown(placement->header.next, static_cast<Canvases2DProvider*>(self)->getKnownChains(), Canvases2DClient::kName, "drawPlaced");
            static_cast<Canvases2DProvider*>(self)->drawPlaced(list, Canvases2DClient::Placement::fromC(*placement));
        });
        // clang-format on
    }

    static HaylenResult drawLightEntry(void* self, const HaylenGraphics2DCanvases2DLight* light, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Canvases2DClient::kName, "drawLight", {{light == nullptr ? nullptr : &light->header, HAYLEN_GRAPHICS2D_CANVASES2D_LIGHT_TYPE, "haylen.graphics2d.Canvases2D.Light"}}}, [&] {
            haylen::core::ContractChain::requireKnown(light->header.next, static_cast<Canvases2DProvider*>(self)->getKnownChains(), Canvases2DClient::kName, "drawLight");
            static_cast<Canvases2DProvider*>(self)->drawLight(Canvases2DClient::Light::fromC(*light));
        });
        // clang-format on
    }

    static HaylenResult drawOccluderEntry(void* self, const HaylenGraphics2DCanvases2DOccluder* occluder, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Canvases2DClient::kName, "drawOccluder", {{occluder == nullptr ? nullptr : &occluder->header, HAYLEN_GRAPHICS2D_CANVASES2D_OCCLUDER_TYPE, "haylen.graphics2d.Canvases2D.Occluder"}}}, [&] {
            haylen::core::ContractChain::requireKnown(occluder->header.next, static_cast<Canvases2DProvider*>(self)->getKnownChains(), Canvases2DClient::kName, "drawOccluder");
            static_cast<Canvases2DProvider*>(self)->drawOccluder(Canvases2DClient::Occluder::fromC(*occluder));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenGraphics2DCanvases2DTable& getTable() noexcept {
        static constexpr HaylenGraphics2DCanvases2DTable table{.beginScreen = &Canvases2DProvider::beginScreenEntry, .beginWorld = &Canvases2DProvider::beginWorldEntry, .beginTarget = &Canvases2DProvider::beginTargetEntry, .beginTargetWorld = &Canvases2DProvider::beginTargetWorldEntry, .draw = &Canvases2DProvider::drawEntry, .getDefaultPlacement = &Canvases2DProvider::getDefaultPlacementEntry, .drawPlaced = &Canvases2DProvider::drawPlacedEntry, .drawLight = &Canvases2DProvider::drawLightEntry, .drawOccluder = &Canvases2DProvider::drawOccluderEntry};
        return table;
    }
};

} // namespace haylen::graphics2d
