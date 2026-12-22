// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `1db955b9c7974e2b402cd04669c303cae2fb6349e1257d1eefadf17dcde722c7`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/3d/physics/StepHook3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::physics3d {

// The client of the service `haylen.physics3d.Worlds3D`, which calls the table of its provider. The 3D physics worlds that the plugin made for the worlds of nodes, as handles, with the step hooks that plugins add to them.
class Worlds3DClient final {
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

        [[nodiscard]] static HaylenPhysics3DWorlds3DWorld toC(const World& value) noexcept {
            HaylenPhysics3DWorlds3DWorld result{};
            result.header.type = HAYLEN_PHYSICS3D_WORLDS3D_WORLD_TYPE;
            result.header.next = value.next;
            result.world = value.world;
            result.backend = haylen::core::ContractValues::toC(value.backend);
            return result;
        }
        [[nodiscard]] static World fromC(const HaylenPhysics3DWorlds3DWorld& value) noexcept {
            World result;
            result.world = value.world;
            result.backend = haylen::core::ContractValues::fromC(value.backend);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics3d.Worlds3D";

    Worlds3DClient() = default;
    explicit Worlds3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DWorlds3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void listWorlds(HaylenSink worlds) const noexcept {
        table->listWorlds(self, worlds);
    }

    [[nodiscard]] HaylenHandle addStepHook(HaylenHandle world, Worlds3DClient::StepPhase phase, StepHook3DClient hook, HaylenOwner owner) const {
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

  private:
    const HaylenPhysics3DWorlds3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::Worlds3DClient::StepPhase> : EnumTable<haylen::physics3d::Worlds3DClient::StepPhase> {
    static constexpr std::array<Entry, 2> kNames{{{"before", Value::Before}, {"after", Value::After}}};
};

} // namespace haylen::core
