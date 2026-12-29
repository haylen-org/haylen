// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `1d8d092ad3bb0d5e9e2e2513889d342793e70f7b02cd864db4acef1146411ee6`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::core {

// The client of the interface `haylen.core.StageHook`, which calls the table of its provider. A hook of a stage of the frame that a plugin adds while the app runs.
class StageHookClient final {
  public:
    // What a run of a hook receives.
    struct Context {
        static constexpr std::uint64_t kType = HAYLEN_CORE_STAGE_HOOK_CONTEXT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.StageHook.Context";

        HaylenName stage{};
        std::uint64_t frame{};
        double delta{};
        double step{};
        bool drawing{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreStageHookContext toC(const Context& value) noexcept {
            HaylenCoreStageHookContext result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.stage = value.stage;
            result.frame = value.frame;
            result.delta = value.delta;
            result.step = value.step;
            result.drawing = value.drawing;
            return result;
        }
        [[nodiscard]] static Context fromC(const HaylenCoreStageHookContext& value) noexcept {
            Context result;
            result.stage = value.stage;
            result.frame = value.frame;
            result.delta = value.delta;
            result.step = value.step;
            result.drawing = value.drawing;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.core.StageHook";

    StageHookClient() = default;
    explicit StageHookClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreStageHookTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->run == nullptr) {
            return "the function \"run\"";
        }
        return {};
    }

    void run(const StageHookClient::Context& context) const {
        const HaylenCoreStageHookContext contextValue = StageHookClient::Context::toC(context);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->run(self, &contextValue, failure.getError());
        failure.check(code, kName, "run");
    }

  private:
    const HaylenCoreStageHookTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
