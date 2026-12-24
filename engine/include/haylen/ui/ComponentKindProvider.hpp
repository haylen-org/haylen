// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `c4d6567af858f20a31705081415d3e85d24c573ebb99a9515f0755a37e88cb7e`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/ComponentChildrenClient.hpp"
#include "haylen/ui/ComponentKindClient.hpp"
#include "haylen/ui/PainterClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.ComponentKind`, whose object fills the table of the contract with the functions of the class.
class ComponentKindProvider {
  public:
    virtual ~ComponentKindProvider() = default;

    ComponentKindProvider(const ComponentKindProvider&) = delete;
    ComponentKindProvider& operator=(const ComponentKindProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ComponentKindClient getClient() noexcept {
        return ComponentKindClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ComponentKindProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ComponentKindProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenInstance create(const ComponentKindClient::Node& options) = 0;
    virtual void destroy(HaylenInstance /*node*/) noexcept {}
    [[nodiscard]] virtual haylen::math::Vec2 measure(HaylenInstance /*node*/, haylen::math::Vec2 /*available*/, ComponentChildrenClient /*children*/) {
        return {};
    }
    virtual void arrange(HaylenInstance /*node*/, haylen::math::Rect2D /*bounds*/, ComponentChildrenClient /*children*/) {}
    virtual void paint(HaylenInstance node, PainterClient painter, haylen::math::Rect2D bounds) = 0;

  protected:
    ComponentKindProvider() = default;

  private:
    static HaylenResult createEntry(void* self, const HaylenUiComponentKindNode* options, HaylenInstance* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentKindClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_UI_COMPONENT_KIND_NODE_TYPE, "haylen.ui.ComponentKind.Node"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ComponentKindProvider*>(self)->getKnownChains(), ComponentKindClient::kName, "create");
            *result = static_cast<ComponentKindProvider*>(self)->create(ComponentKindClient::Node::fromC(*options));
        });
        // clang-format on
    }

    static void destroyEntry(void* self, HaylenInstance node) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ComponentKindClient::kName, "destroy", {}}, [&]() noexcept { static_cast<ComponentKindProvider*>(self)->destroy(node); });
    }

    static HaylenResult measureEntry(void* self, HaylenInstance node, HaylenVec2 available, HaylenObject children, HaylenVec2* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentKindClient::kName, "measure", {}}, [&] {
            haylen::core::ContractArguments::require(children, ComponentKindClient::kName, "measure", "children");
            *result = haylen::core::ContractValues::toC(static_cast<ComponentKindProvider*>(self)->measure(node, haylen::core::ContractValues::fromC(available), ComponentChildrenClient(children)));
        });
        // clang-format on
    }

    static HaylenResult arrangeEntry(void* self, HaylenInstance node, HaylenRect bounds, HaylenObject children, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentKindClient::kName, "arrange", {}}, [&] {
            haylen::core::ContractArguments::require(children, ComponentKindClient::kName, "arrange", "children");
            static_cast<ComponentKindProvider*>(self)->arrange(node, haylen::core::ContractValues::fromC(bounds), ComponentChildrenClient(children));
        });
        // clang-format on
    }

    static HaylenResult paintEntry(void* self, HaylenInstance node, HaylenObject painter, HaylenRect bounds, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentKindClient::kName, "paint", {}}, [&] {
            haylen::core::ContractArguments::require(painter, ComponentKindClient::kName, "paint", "painter");
            static_cast<ComponentKindProvider*>(self)->paint(node, PainterClient(painter), haylen::core::ContractValues::fromC(bounds));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenUiComponentKindTable& getTable() noexcept {
        static constexpr HaylenUiComponentKindTable table{.create = &ComponentKindProvider::createEntry, .destroy = &ComponentKindProvider::destroyEntry, .measure = &ComponentKindProvider::measureEntry, .arrange = &ComponentKindProvider::arrangeEntry, .paint = &ComponentKindProvider::paintEntry};
        return table;
    }
};

} // namespace haylen::ui
