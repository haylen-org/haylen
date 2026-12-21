// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `ac131fd31c622033c1b161a516045029a3b446c549f81f160fc7485e8e18a929`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/2d/physics/StepHook2DClient.hpp"
#include "haylen/2d/physics/WorldHelper2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::physics2d {

// The client of the service `haylen.physics2d.Worlds2D`, which calls the table of its provider. The 2D physics worlds that the plugin made for the worlds of nodes, as handles, with the step hooks and helpers that plugins add to them.
class Worlds2DClient final {
  public:
    // When a hook runs in a step.
    enum class StepPhase : std::uint32_t {
        Before,
        After,
    };

    // A world that lives.
    struct World {
        HaylenHandle world{};
        std::string_view backend{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DWorlds2DWorld toC(const World& value) noexcept {
            HaylenPhysics2DWorlds2DWorld result{};
            result.header.type = HAYLEN_PHYSICS2D_WORLDS2D_WORLD_TYPE;
            result.header.next = value.next;
            result.world = value.world;
            result.backend = haylen::core::ContractValues::toC(value.backend);
            return result;
        }
        [[nodiscard]] static World fromC(const HaylenPhysics2DWorlds2DWorld& value) noexcept {
            World result;
            result.world = value.world;
            result.backend = haylen::core::ContractValues::fromC(value.backend);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics2d.Worlds2D";

    Worlds2DClient() = default;
    explicit Worlds2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics2DWorlds2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void listWorlds(HaylenSink worlds) const noexcept {
        table->listWorlds(self, worlds);
    }

    [[nodiscard]] HaylenHandle addStepHook(HaylenHandle world, Worlds2DClient::StepPhase phase, StepHook2DClient hook, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addStepHook(self, world, static_cast<std::uint32_t>(phase), hook.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "addStepHook");
        return result;
    }

    void removeStepHook(HaylenHandle hook) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeStepHook(self, hook, failure.getError());
        failure.check(code, kName, "removeStepHook");
    }

    [[nodiscard]] HaylenHandle addHelper(HaylenHandle world, WorldHelper2DClient helper, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addHelper(self, world, helper.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "addHelper");
        return result;
    }

    void removeHelper(HaylenHandle helper) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeHelper(self, helper, failure.getError());
        failure.check(code, kName, "removeHelper");
    }

  private:
    const HaylenPhysics2DWorlds2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::physics2d::Worlds2DClient::StepPhase> : EnumTable<haylen::physics2d::Worlds2DClient::StepPhase> {
    static constexpr std::array<Entry, 2> kNames{{{"before", Value::Before}, {"after", Value::After}}};
};

} // namespace haylen::core
