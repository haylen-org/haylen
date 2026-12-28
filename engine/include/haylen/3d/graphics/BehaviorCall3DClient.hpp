// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `b14f6032fc167339908550f0b43e4372dfa734e947e2516065bb8f640c33b42f`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics3d {

// The client of the interface `haylen.graphics3d.BehaviorCall3D`, which calls the table of its provider. One run of a node of a behavior graph, through which its operation reads the inputs, writes the outputs and activates the flows, each by its place among the sockets of its kind that the operation declared. It stays valid for the call alone.
class BehaviorCall3DClient final {
  public:
    // The type of a value of a behavior graph.
    enum class ValueType : std::uint32_t {
        Bool,
        Float,
        Float2,
        Float3,
        Float4,
        Float2x2,
        Float3x3,
        Float4x4,
        Int,
        Ref,
        Custom,
    };

    // A value of a behavior graph.
    struct Value {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_BEHAVIOR_CALL3D_VALUE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.BehaviorCall3D.Value";

        BehaviorCall3DClient::ValueType type{};
        std::span<const double> numbers{};
        std::string_view reference{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DBehaviorCall3DValue toC(const Value& value) noexcept {
            HaylenGraphics3DBehaviorCall3DValue result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.type = static_cast<std::uint32_t>(value.type);
            result.numbers = value.numbers.data();
            result.numbersCount = value.numbers.size();
            result.reference = haylen::core::ContractValues::toC(value.reference);
            return result;
        }
        [[nodiscard]] static Value fromC(const HaylenGraphics3DBehaviorCall3DValue& value) noexcept {
            Value result;
            result.type = static_cast<BehaviorCall3DClient::ValueType>(value.type);
            result.numbers = value.numbersCount == 0 ? std::span<const double>() : std::span<const double>(value.numbers, value.numbersCount);
            result.reference = haylen::core::ContractValues::fromC(value.reference);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics3d.BehaviorCall3D";

    BehaviorCall3DClient() = default;
    explicit BehaviorCall3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DBehaviorCall3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getInput == nullptr) {
            return "the function \"getInput\"";
        }
        if (table->setOutput == nullptr) {
            return "the function \"setOutput\"";
        }
        if (table->follow == nullptr) {
            return "the function \"follow\"";
        }
        if (table->resume == nullptr) {
            return "the function \"resume\"";
        }
        if (table->delay == nullptr) {
            return "the function \"delay\"";
        }
        if (table->cancelDelays == nullptr) {
            return "the function \"cancelDelays\"";
        }
        if (table->getState == nullptr) {
            return "the function \"getState\"";
        }
        if (table->setState == nullptr) {
            return "the function \"setState\"";
        }
        if (table->getProperty == nullptr) {
            return "the function \"getProperty\"";
        }
        if (table->setProperty == nullptr) {
            return "the function \"setProperty\"";
        }
        if (table->getTime == nullptr) {
            return "the function \"getTime\"";
        }
        return {};
    }

    [[nodiscard]] BehaviorCall3DClient::Value getInput(std::uint32_t input) const {
        HaylenGraphics3DBehaviorCall3DValue result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInput(self, input, &result, failure.getError());
        failure.check(code, kName, "getInput");
        return BehaviorCall3DClient::Value::fromC(result);
    }

    void setOutput(std::uint32_t output, const BehaviorCall3DClient::Value& value) const {
        const HaylenGraphics3DBehaviorCall3DValue valueValue = BehaviorCall3DClient::Value::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setOutput(self, output, &valueValue, failure.getError());
        failure.check(code, kName, "setOutput");
    }

    void follow(std::uint32_t flow) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->follow(self, flow, failure.getError());
        failure.check(code, kName, "follow");
    }

    void resume(std::uint32_t step) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->resume(self, step, failure.getError());
        failure.check(code, kName, "resume");
    }

    [[nodiscard]] bool delay(std::uint32_t flow, double seconds) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->delay(self, flow, seconds, &result, failure.getError());
        failure.check(code, kName, "delay");
        return result;
    }

    void cancelDelays() const noexcept {
        table->cancelDelays(self);
    }

    [[nodiscard]] std::int64_t getState(std::uint32_t index) const {
        int64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getState(self, index, &result, failure.getError());
        failure.check(code, kName, "getState");
        return result;
    }

    void setState(std::uint32_t index, std::int64_t value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setState(self, index, value, failure.getError());
        failure.check(code, kName, "setState");
    }

    [[nodiscard]] BehaviorCall3DClient::Value getProperty(std::string_view pointer) const {
        HaylenGraphics3DBehaviorCall3DValue result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getProperty(self, haylen::core::ContractValues::toC(pointer), &result, failure.getError());
        failure.check(code, kName, "getProperty");
        return BehaviorCall3DClient::Value::fromC(result);
    }

    void setProperty(std::string_view pointer, const BehaviorCall3DClient::Value& value) const {
        const HaylenGraphics3DBehaviorCall3DValue valueValue = BehaviorCall3DClient::Value::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setProperty(self, haylen::core::ContractValues::toC(pointer), &valueValue, failure.getError());
        failure.check(code, kName, "setProperty");
    }

    [[nodiscard]] double getTime() const noexcept {
        return table->getTime(self);
    }

  private:
    const HaylenGraphics3DBehaviorCall3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::BehaviorCall3DClient::ValueType> : EnumTable<haylen::graphics3d::BehaviorCall3DClient::ValueType> {
    static constexpr std::array<Entry, 11> kNames{{{"bool", Value::Bool}, {"float", Value::Float}, {"float2", Value::Float2}, {"float3", Value::Float3}, {"float4", Value::Float4}, {"float2x2", Value::Float2x2}, {"float3x3", Value::Float3x3}, {"float4x4", Value::Float4x4}, {"int", Value::Int}, {"ref", Value::Ref}, {"custom", Value::Custom}}};
};

} // namespace haylen::core
