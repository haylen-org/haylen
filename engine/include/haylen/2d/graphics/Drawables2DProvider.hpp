// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `6545db839e8faa70e3a01c1ac768feb426f4290ad775b048890a60703c567d5c`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/graphics/Drawables2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::graphics2d {

// The base of an implementation of `haylen.graphics2d.Drawables2D`, whose object fills the table of the contract with the functions of the class.
class Drawables2DProvider {
  public:
    virtual ~Drawables2DProvider() = default;

    Drawables2DProvider(const Drawables2DProvider&) = delete;
    Drawables2DProvider& operator=(const Drawables2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Drawables2DClient getClient() noexcept {
        return Drawables2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Drawables2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Drawables2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Drawables2DClient getInner() const noexcept {
        return Drawables2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual Drawables2DClient::Drawing getDefaultDrawing() noexcept = 0;
    virtual void setDrawing(HaylenInstance component, const Drawables2DClient::Drawing& drawing) = 0;

  protected:
    Drawables2DProvider() = default;

  private:
    HaylenObject inner{};

    static void getDefaultDrawingEntry(void* self, HaylenGraphics2DDrawables2DDrawing* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Drawables2DClient::kName, "getDefaultDrawing", {}}, [&]() noexcept { *result = Drawables2DClient::Drawing::toC(static_cast<Drawables2DProvider*>(self)->getDefaultDrawing()); });
    }

    static HaylenResult setDrawingEntry(void* self, HaylenInstance component, const HaylenGraphics2DDrawables2DDrawing* drawing, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Drawables2DClient::kName, "setDrawing", {{drawing == nullptr ? nullptr : &drawing->header, HAYLEN_GRAPHICS2D_DRAWABLES2D_DRAWING_TYPE, "haylen.graphics2d.Drawables2D.Drawing"}}}, [&] {
            haylen::core::ContractChain::requireKnown(drawing->header.next, static_cast<Drawables2DProvider*>(self)->getKnownChains(), Drawables2DClient::kName, "setDrawing");
            static_cast<Drawables2DProvider*>(self)->setDrawing(component, Drawables2DClient::Drawing::fromC(*drawing));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenGraphics2DDrawables2DTable& getTable() noexcept {
        static constexpr HaylenGraphics2DDrawables2DTable table{.getDefaultDrawing = &Drawables2DProvider::getDefaultDrawingEntry, .setDrawing = &Drawables2DProvider::setDrawingEntry};
        return table;
    }
};

} // namespace haylen::graphics2d
