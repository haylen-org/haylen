// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `1e9ed4ff08926d1521a04d044e68f5051c7f6364b1006ada8e5e83f1f2498379`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/StageHookClient.hpp"

namespace haylen::core {

// The client of the service `haylen.core.StageHooks`, which calls the table of its provider. The hooks that plugins add to the stages of the frame while the app runs, such as the hooks of scripts, which run among the hooks that the definitions of plugins declare, placed by the same `before` and `after`. A hook runs from the next run of its stage on, and a hook that leaves runs no more, also within the run of its stage.
class StageHooksClient final {
  public:
    // Where a hook runs among the other hooks of its stage.
    struct Placement {
        static constexpr std::uint64_t kType = HAYLEN_CORE_STAGE_HOOKS_PLACEMENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.StageHooks.Placement";

        std::string_view plugin{};
        std::span<const HaylenString> before{};
        std::span<const HaylenString> after{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreStageHooksPlacement toC(const Placement& value) noexcept {
            HaylenCoreStageHooksPlacement result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.plugin = core::ContractValues::toC(value.plugin);
            result.before = value.before.data();
            result.beforeCount = value.before.size();
            result.after = value.after.data();
            result.afterCount = value.after.size();
            return result;
        }
        [[nodiscard]] static Placement fromC(const HaylenCoreStageHooksPlacement& value) noexcept {
            Placement result;
            result.plugin = core::ContractValues::fromC(value.plugin);
            result.before = value.beforeCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.before, value.beforeCount);
            result.after = value.afterCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.after, value.afterCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.core.StageHooks";

    StageHooksClient() = default;
    explicit StageHooksClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreStageHooksTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view stage, const StageHooksClient::Placement& placement, StageHookClient hook, HaylenOwner owner) const {
        const HaylenCoreStageHooksPlacement placementValue = StageHooksClient::Placement::toC(placement);
        HaylenHandle result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, core::ContractValues::toC(stage), &placementValue, hook.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle hook) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, hook, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenCoreStageHooksTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
