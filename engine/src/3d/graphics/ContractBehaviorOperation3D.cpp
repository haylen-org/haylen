#include "3d/graphics/ContractBehaviorOperation3D.hpp"

#include <string>
#include <utility>
#include <vector>

#include "3d/graphics/ContractBehaviorCall3D.hpp"
#include "haylen/3d/nodes/BehaviorGraph3D.hpp"
#include "haylen/3d/nodes/BehaviorGraphData3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::graphics3d {

using nodes3d::BehaviorGraph3D;
using nodes3d::BehaviorGraphData3D;
using nodes3d::BehaviorSetup3D;
using nodes3d::BehaviorValue3D;

std::unique_ptr<nodes3d::BehaviorOperation3D> ContractBehaviorOperation3D::make(BehaviorOperation3DClient client, const core::Lifetime& added, BehaviorSetup3D& setup) {
    const BehaviorGraphData3D::Node& source = setup.getNode();
    core::Json configuration = core::Json::object();
    for (const auto& [key, value] : source.configuration) {
        configuration[key] = value;
    }

    std::vector<HaylenGraphics3DBehaviorOperation3DSocket> inputs;
    inputs.reserve(source.inputs.size());
    for (const BehaviorGraphData3D::Input& input : source.inputs) {
        BehaviorOperation3DClient::Socket socket;
        socket.id = input.id;
        socket.type = core::ContractEnums::convert<BehaviorCall3DClient::ValueType>(setup.getInput(input.id), "type of an input of a behavior graph");
        inputs.push_back(BehaviorOperation3DClient::Socket::toC(socket));
    }

    std::vector<Declared> declared;
    const std::string text = configuration.dump();
    BehaviorOperation3DClient::Options options;
    options.configuration = text;
    options.inputs = inputs;
    BehaviorOperation3DClient::Node node;
    try {
        node = client.create(HaylenSink{.write = &ContractBehaviorOperation3D::collect, .user = &declared}, options);
    } catch (const core::ContractError& failure) {
        if (failure.getResult() == HAYLEN_RESULT_UNSUPPORTED) {
            return nullptr;
        }

        if (failure.getResult() == HAYLEN_RESULT_INVALID) {
            setup.fail("breaks a rule of its operation", failure.what());
        }

        throw;
    }

    // The node belongs to the operation from here on, so a socket that the graph refuses lets go of it.
    auto operation = std::make_unique<ContractBehaviorOperation3D>(client, added, node);
    for (const Declared& socket : declared) {
        declare(setup, socket);
    }

    const auto trigger = node.trigger;
    if (trigger != BehaviorOperation3DClient::Trigger::None) {
        setup.setTrigger(core::ContractEnums::convert<BehaviorGraph3D::Trigger::Kind>(trigger, "trigger of a behavior operation"), 0, false);
    }

    setup.setStateSize(node.stateCount);
    return operation;
}

ContractBehaviorOperation3D::ContractBehaviorOperation3D(BehaviorOperation3DClient client, core::Lifetime added, const BehaviorOperation3DClient::Node& given) : operation(client), lifetime(std::move(added)), node(given) {}

ContractBehaviorOperation3D::~ContractBehaviorOperation3D() {
    if (!lifetime.isEnded()) {
        operation.destroy(node.id);
    }
}

void ContractBehaviorOperation3D::evaluate(nodes3d::BehaviorCall3D& call) const {
    if (lifetime.isEnded()) {
        return;
    }

    ContractBehaviorCall3D run(call, node.stateCount, false);
    operation.evaluate(node.id, run.getClient());
}

// The inputs hold their values from before the run, whatever the operation changes before it reads them.
void ContractBehaviorOperation3D::activate(nodes3d::BehaviorCall3D& call, std::size_t entry, std::uint32_t step) const {
    if (lifetime.isEnded()) {
        return;
    }

    call.readInputs();
    ContractBehaviorCall3D run(call, node.stateCount, true);
    BehaviorOperation3DClient::Activation activation;
    activation.entry = static_cast<std::uint32_t>(entry);
    activation.step = step;
    operation.activate(node.id, run.getClient(), activation);
}

void ContractBehaviorOperation3D::declare(BehaviorSetup3D& setup, const Declared& socket) {
    switch (socket.kind) {
    case BehaviorOperation3DClient::SocketKind::Input:
        setup.addInput(socket.id, core::ContractEnums::convert<BehaviorValue3D::Type>(socket.type, "type of an input of a behavior operation"));
        return;
    case BehaviorOperation3DClient::SocketKind::Output:
        setup.addOutput(socket.id, core::ContractEnums::convert<BehaviorValue3D::Type>(socket.type, "type of an output of a behavior operation"));
        return;
    case BehaviorOperation3DClient::SocketKind::Entry:
        setup.addEntry(socket.id);
        return;
    case BehaviorOperation3DClient::SocketKind::Flow:
        setup.addFlow(socket.id);
        return;
    }

    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "A behavior operation declares a socket of a kind that the engine does not have.");
}

void ContractBehaviorOperation3D::collect(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const auto socket = BehaviorOperation3DClient::Socket::fromC(*static_cast<const HaylenGraphics3DBehaviorOperation3DSocket*>(item));
        static_cast<std::vector<Declared>*>(user)->push_back({.kind = socket.kind, .id = std::string(socket.id), .type = socket.type});
    });
    // clang-format on
}

} // namespace haylen::graphics3d
