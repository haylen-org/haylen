// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `9d2d6a616ea2b7b9b90bb5c8b2e36b85477e8a2051939485502bac0992154d32`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/BehaviorCall3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics3d {

// The client of the interface `haylen.graphics3d.BehaviorOperation3D`, which calls the table of its provider. An operation of the nodes of behavior graphs that a glTF extension defines, such as one that spawns an enemy. The engine asks it once for each node of a graph that names it, and every copy of the model that runs the graph shares the answer, so what a node remembers lives in the numbers that the graph keeps for it.
class BehaviorOperation3DClient final {
  public:
    // What a socket of a node carries.
    enum class SocketKind : std::uint32_t {
        Input,
        Output,
        Entry,
        Flow,
    };

    // What activates a node besides the flows that lead to it.
    enum class Trigger : std::uint32_t {
        None,
        Start,
        Tick,
    };

    // A socket of a node.
    struct Socket {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_BEHAVIOR_OPERATION3D_SOCKET_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.BehaviorOperation3D.Socket";

        BehaviorOperation3DClient::SocketKind kind{};
        std::string_view id{};
        BehaviorCall3DClient::ValueType type{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DBehaviorOperation3DSocket toC(const Socket& value) noexcept {
            HaylenGraphics3DBehaviorOperation3DSocket result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.id = haylen::core::ContractValues::toC(value.id);
            result.type = static_cast<std::uint32_t>(value.type);
            return result;
        }
        [[nodiscard]] static Socket fromC(const HaylenGraphics3DBehaviorOperation3DSocket& value) noexcept {
            Socket result;
            result.kind = static_cast<BehaviorOperation3DClient::SocketKind>(value.kind);
            result.id = haylen::core::ContractValues::fromC(value.id);
            result.type = static_cast<BehaviorCall3DClient::ValueType>(value.type);
            result.next = value.header.next;
            return result;
        }
    };

    // A node of a graph that names the operation.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_BEHAVIOR_OPERATION3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.BehaviorOperation3D.Options";

        std::string_view configuration{};
        std::span<const HaylenGraphics3DBehaviorOperation3DSocket> inputs{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DBehaviorOperation3DOptions toC(const Options& value) noexcept {
            HaylenGraphics3DBehaviorOperation3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.configuration = haylen::core::ContractValues::toC(value.configuration);
            result.inputs = value.inputs.data();
            result.inputsCount = value.inputs.size();
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenGraphics3DBehaviorOperation3DOptions& value) noexcept {
            Options result;
            result.configuration = haylen::core::ContractValues::fromC(value.configuration);
            result.inputs = value.inputsCount == 0 ? std::span<const HaylenGraphics3DBehaviorOperation3DSocket>() : std::span<const HaylenGraphics3DBehaviorOperation3DSocket>(value.inputs, value.inputsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // What the operation keeps for a node.
    struct Node {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_BEHAVIOR_OPERATION3D_NODE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.BehaviorOperation3D.Node";

        std::uint64_t id{};
        BehaviorOperation3DClient::Trigger trigger{};
        std::uint32_t stateCount{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DBehaviorOperation3DNode toC(const Node& value) noexcept {
            HaylenGraphics3DBehaviorOperation3DNode result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = value.id;
            result.trigger = static_cast<std::uint32_t>(value.trigger);
            result.stateCount = value.stateCount;
            return result;
        }
        [[nodiscard]] static Node fromC(const HaylenGraphics3DBehaviorOperation3DNode& value) noexcept {
            Node result;
            result.id = value.id;
            result.trigger = static_cast<BehaviorOperation3DClient::Trigger>(value.trigger);
            result.stateCount = value.stateCount;
            result.next = value.header.next;
            return result;
        }
    };

    // Why a node runs.
    struct Activation {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_BEHAVIOR_OPERATION3D_ACTIVATION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.BehaviorOperation3D.Activation";

        std::uint32_t entry{};
        std::uint32_t step{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DBehaviorOperation3DActivation toC(const Activation& value) noexcept {
            HaylenGraphics3DBehaviorOperation3DActivation result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.entry = value.entry;
            result.step = value.step;
            return result;
        }
        [[nodiscard]] static Activation fromC(const HaylenGraphics3DBehaviorOperation3DActivation& value) noexcept {
            Activation result;
            result.entry = value.entry;
            result.step = value.step;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics3d.BehaviorOperation3D";

    BehaviorOperation3DClient() = default;
    explicit BehaviorOperation3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DBehaviorOperation3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->create == nullptr) {
            return "the function \"create\"";
        }
        if (table->evaluate == nullptr && table->activate == nullptr) {
            return "one of the functions \"evaluate\" and \"activate\"";
        }
        return {};
    }

    [[nodiscard]] BehaviorOperation3DClient::Node create(HaylenSink sockets, const BehaviorOperation3DClient::Options& options) const {
        const HaylenGraphics3DBehaviorOperation3DOptions optionsValue = BehaviorOperation3DClient::Options::toC(options);
        HaylenGraphics3DBehaviorOperation3DNode result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, sockets, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return BehaviorOperation3DClient::Node::fromC(result);
    }

    void evaluate(std::uint64_t node, BehaviorCall3DClient call) const {
        if (table->evaluate == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The operation computes no outputs of a node without entries and without a trigger.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->evaluate(self, node, call.getObject(), failure.getError());
        failure.check(code, kName, "evaluate");
    }

    void activate(std::uint64_t node, BehaviorCall3DClient call, const BehaviorOperation3DClient::Activation& activation) const {
        if (table->activate == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The operation runs no node that a flow or a trigger activates.");
        }
        const HaylenGraphics3DBehaviorOperation3DActivation activationValue = BehaviorOperation3DClient::Activation::toC(activation);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->activate(self, node, call.getObject(), &activationValue, failure.getError());
        failure.check(code, kName, "activate");
    }

    void destroy(std::uint64_t node) const noexcept {
        if (table->destroy == nullptr) {
            return;
        }
        table->destroy(self, node);
    }

  private:
    const HaylenGraphics3DBehaviorOperation3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::BehaviorOperation3DClient::SocketKind> : EnumTable<haylen::graphics3d::BehaviorOperation3DClient::SocketKind> {
    static constexpr std::array<Entry, 4> kNames{{{"input", Value::Input}, {"output", Value::Output}, {"entry", Value::Entry}, {"flow", Value::Flow}}};
};

template <> struct EnumNames<haylen::graphics3d::BehaviorOperation3DClient::Trigger> : EnumTable<haylen::graphics3d::BehaviorOperation3DClient::Trigger> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"start", Value::Start}, {"tick", Value::Tick}}};
};

} // namespace haylen::core
