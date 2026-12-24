// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `6d189a360c91107eb1e0c6da4b5a968989c2ce55ef94d2618b55f8f591a219d6`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/EffectImages3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.EffectImages3D`, whose object fills the table of the contract with the functions of the class.
class EffectImages3DProvider {
  public:
    virtual ~EffectImages3DProvider() = default;

    EffectImages3DProvider(const EffectImages3DProvider&) = delete;
    EffectImages3DProvider& operator=(const EffectImages3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] EffectImages3DClient getClient() noexcept {
        return EffectImages3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static EffectImages3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<EffectImages3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual EffectImages3DClient::Image get(std::string_view name, const EffectImages3DClient::Shape& shape) = 0;
    [[nodiscard]] virtual EffectImages3DClient::Turns getTurns(std::string_view name, const EffectImages3DClient::Shape& shape) = 0;
    [[nodiscard]] virtual EffectImages3DClient::Image getLast(std::string_view name, const EffectImages3DClient::Shape& shape) = 0;

  protected:
    EffectImages3DProvider() = default;

  private:
    static HaylenResult getEntry(void* self, HaylenString name, const HaylenGraphics3DEffectImages3DShape* shape, HaylenGraphics3DEffectImages3DImage* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EffectImages3DClient::kName, "get", {{shape == nullptr ? nullptr : &shape->header, HAYLEN_GRAPHICS3D_EFFECT_IMAGES3D_SHAPE_TYPE, "haylen.graphics3d.EffectImages3D.Shape"}}}, [&] {
            haylen::core::ContractChain::requireKnown(shape->header.next, static_cast<EffectImages3DProvider*>(self)->getKnownChains(), EffectImages3DClient::kName, "get");
            *result = EffectImages3DClient::Image::toC(static_cast<EffectImages3DProvider*>(self)->get(haylen::core::ContractValues::fromC(name), EffectImages3DClient::Shape::fromC(*shape)));
        });
        // clang-format on
    }

    static HaylenResult getTurnsEntry(void* self, HaylenString name, const HaylenGraphics3DEffectImages3DShape* shape, HaylenGraphics3DEffectImages3DTurns* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EffectImages3DClient::kName, "getTurns", {{shape == nullptr ? nullptr : &shape->header, HAYLEN_GRAPHICS3D_EFFECT_IMAGES3D_SHAPE_TYPE, "haylen.graphics3d.EffectImages3D.Shape"}}}, [&] {
            haylen::core::ContractChain::requireKnown(shape->header.next, static_cast<EffectImages3DProvider*>(self)->getKnownChains(), EffectImages3DClient::kName, "getTurns");
            *result = EffectImages3DClient::Turns::toC(static_cast<EffectImages3DProvider*>(self)->getTurns(haylen::core::ContractValues::fromC(name), EffectImages3DClient::Shape::fromC(*shape)));
        });
        // clang-format on
    }

    static HaylenResult getLastEntry(void* self, HaylenString name, const HaylenGraphics3DEffectImages3DShape* shape, HaylenGraphics3DEffectImages3DImage* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EffectImages3DClient::kName, "getLast", {{shape == nullptr ? nullptr : &shape->header, HAYLEN_GRAPHICS3D_EFFECT_IMAGES3D_SHAPE_TYPE, "haylen.graphics3d.EffectImages3D.Shape"}}}, [&] {
            haylen::core::ContractChain::requireKnown(shape->header.next, static_cast<EffectImages3DProvider*>(self)->getKnownChains(), EffectImages3DClient::kName, "getLast");
            *result = EffectImages3DClient::Image::toC(static_cast<EffectImages3DProvider*>(self)->getLast(haylen::core::ContractValues::fromC(name), EffectImages3DClient::Shape::fromC(*shape)));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenGraphics3DEffectImages3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DEffectImages3DTable table{.get = &EffectImages3DProvider::getEntry, .getTurns = &EffectImages3DProvider::getTurnsEntry, .getLast = &EffectImages3DProvider::getLastEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
