// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `d0304c297939d2142e9eed09f2563bea2b4b2e998f2e4f73f5408ae684243ece`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/ai/CurveShapeClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::ai {

// The client of the service `haylen.ai.UtilitySelectors`, which calls the table of its provider. The utility selectors that plugins make and drive by their handles, which score each option by the product of its considerations times its weight and choose the best one. Each consideration counts a little more than its own value the more considerations its option has, so an option does not fall behind for having many. The plugin sets the input of each consideration before it scores.
class UtilitySelectorsClient final {
  public:
    // How a selector chooses.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_AI_UTILITY_SELECTORS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ai.UtilitySelectors.Options";

        float tolerance{};
        std::uint64_t seed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAiUtilitySelectorsOptions toC(const Options& value) noexcept {
            HaylenAiUtilitySelectorsOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.tolerance = value.tolerance;
            result.seed = value.seed;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenAiUtilitySelectorsOptions& value) noexcept {
            Options result;
            result.tolerance = value.tolerance;
            result.seed = value.seed;
            result.next = value.header.next;
            return result;
        }
    };

    // A consideration of an option, whose input runs from `minimum` to `maximum` before its curve.
    struct Consideration {
        static constexpr std::uint64_t kType = HAYLEN_AI_UTILITY_SELECTORS_CONSIDERATION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ai.UtilitySelectors.Consideration";

        std::string_view name{};
        float minimum{};
        float maximum{};
        std::string_view shape{};
        CurveShapeClient::Curve curve{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAiUtilitySelectorsConsideration toC(const Consideration& value) noexcept {
            HaylenAiUtilitySelectorsConsideration result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.minimum = value.minimum;
            result.maximum = value.maximum;
            result.shape = haylen::core::ContractValues::toC(value.shape);
            result.curve = CurveShapeClient::Curve::toC(value.curve);
            return result;
        }
        [[nodiscard]] static Consideration fromC(const HaylenAiUtilitySelectorsConsideration& value) noexcept {
            Consideration result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.minimum = value.minimum;
            result.maximum = value.maximum;
            result.shape = haylen::core::ContractValues::fromC(value.shape);
            result.curve = CurveShapeClient::Curve::fromC(value.curve);
            result.next = value.header.next;
            return result;
        }
    };

    // The option that a selector chose.
    struct Choice {
        static constexpr std::uint64_t kType = HAYLEN_AI_UTILITY_SELECTORS_CHOICE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ai.UtilitySelectors.Choice";

        bool found{};
        std::uint32_t option{};
        float score{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAiUtilitySelectorsChoice toC(const Choice& value) noexcept {
            HaylenAiUtilitySelectorsChoice result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.found = value.found;
            result.option = value.option;
            result.score = value.score;
            return result;
        }
        [[nodiscard]] static Choice fromC(const HaylenAiUtilitySelectorsChoice& value) noexcept {
            Choice result;
            result.found = value.found;
            result.option = value.option;
            result.score = value.score;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ai.UtilitySelectors";

    UtilitySelectorsClient() = default;
    explicit UtilitySelectorsClient(HaylenObject object) noexcept : table(static_cast<const HaylenAiUtilitySelectorsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const UtilitySelectorsClient::Options& options) const {
        const HaylenAiUtilitySelectorsOptions optionsValue = UtilitySelectorsClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void release(HaylenHandle selector) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, selector, failure.getError());
        failure.check(code, kName, "release");
    }

    [[nodiscard]] std::uint32_t addOption(HaylenHandle selector, std::string_view name, float weight) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addOption(self, selector, haylen::core::ContractValues::toC(name), weight, &result, failure.getError());
        failure.check(code, kName, "addOption");
        return result;
    }

    [[nodiscard]] std::uint32_t addConsideration(HaylenHandle selector, std::uint32_t option, const UtilitySelectorsClient::Consideration& consideration) const {
        const HaylenAiUtilitySelectorsConsideration considerationValue = UtilitySelectorsClient::Consideration::toC(consideration);
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addConsideration(self, selector, option, &considerationValue, &result, failure.getError());
        failure.check(code, kName, "addConsideration");
        return result;
    }

    void setInput(HaylenHandle selector, std::uint32_t option, std::uint32_t consideration, float value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setInput(self, selector, option, consideration, value, failure.getError());
        failure.check(code, kName, "setInput");
    }

    [[nodiscard]] float score(HaylenHandle selector, std::uint32_t option) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->score(self, selector, option, &result, failure.getError());
        failure.check(code, kName, "score");
        return result;
    }

    [[nodiscard]] UtilitySelectorsClient::Choice choose(HaylenHandle selector) const {
        HaylenAiUtilitySelectorsChoice result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->choose(self, selector, &result, failure.getError());
        failure.check(code, kName, "choose");
        return UtilitySelectorsClient::Choice::fromC(result);
    }

  private:
    const HaylenAiUtilitySelectorsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ai
