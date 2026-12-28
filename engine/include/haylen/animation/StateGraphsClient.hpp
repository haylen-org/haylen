// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `20c612caf143dcd6e767f362bec19fafa129c123f041b81b18f2dd6b148d1e58`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::animation {

// The client of the service `haylen.animation.StateGraphs`, which calls the table of its provider. The state graphs that plugins make while the app runs, such as those of a kit of characters or of an editor, and those of the files that the app loads. A graph holds the states of a character, the clip or the blend tree that each one plays and the transitions between them, checked once, and any number of players of both dimensions share it. It lives until it is released or its owner ends, and for as long as a player or a script holds it.
class StateGraphsClient final {
  public:
    // What a parameter holds.
    enum class Kind : std::uint32_t {
        Number,
        Boolean,
        Trigger,
        Vector,
    };

    // What a graph is made of.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION_STATE_GRAPHS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation.StateGraphs.Options";

        std::string_view document{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimationStateGraphsOptions toC(const Options& value) noexcept {
            HaylenAnimationStateGraphsOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.document = haylen::core::ContractValues::toC(value.document);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenAnimationStateGraphsOptions& value) noexcept {
            Options result;
            result.document = haylen::core::ContractValues::fromC(value.document);
            result.next = value.header.next;
            return result;
        }
    };

    // A state of a graph.
    struct State {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION_STATE_GRAPHS_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation.StateGraphs.State";

        std::string_view name{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimationStateGraphsState toC(const State& value) noexcept {
            HaylenAnimationStateGraphsState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            return result;
        }
        [[nodiscard]] static State fromC(const HaylenAnimationStateGraphsState& value) noexcept {
            State result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.next = value.header.next;
            return result;
        }
    };

    // A parameter of a graph.
    struct Parameter {
        static constexpr std::uint64_t kType = HAYLEN_ANIMATION_STATE_GRAPHS_PARAMETER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.animation.StateGraphs.Parameter";

        std::string_view name{};
        StateGraphsClient::Kind kind{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAnimationStateGraphsParameter toC(const Parameter& value) noexcept {
            HaylenAnimationStateGraphsParameter result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.kind = static_cast<std::uint32_t>(value.kind);
            return result;
        }
        [[nodiscard]] static Parameter fromC(const HaylenAnimationStateGraphsParameter& value) noexcept {
            Parameter result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.kind = static_cast<StateGraphsClient::Kind>(value.kind);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.animation.StateGraphs";

    StateGraphsClient() = default;
    explicit StateGraphsClient(HaylenObject object) noexcept : table(static_cast<const HaylenAnimationStateGraphsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const StateGraphsClient::Options& options) const {
        const HaylenAnimationStateGraphsOptions optionsValue = StateGraphsClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void getStates(HaylenHandle graph, HaylenSink states) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getStates(self, graph, states, failure.getError());
        failure.check(code, kName, "getStates");
    }

    void getParameters(HaylenHandle graph, HaylenSink parameters) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getParameters(self, graph, parameters, failure.getError());
        failure.check(code, kName, "getParameters");
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle graph) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, graph, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, owner, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return result;
    }

    void release(HaylenHandle graph) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, graph, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenAnimationStateGraphsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::animation

namespace haylen::core {

template <> struct EnumNames<haylen::animation::StateGraphsClient::Kind> : EnumTable<haylen::animation::StateGraphsClient::Kind> {
    static constexpr std::array<Entry, 4> kNames{{{"number", Value::Number}, {"boolean", Value::Boolean}, {"trigger", Value::Trigger}, {"vector", Value::Vector}}};
};

} // namespace haylen::core
