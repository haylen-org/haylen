#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Behavior3D.hpp"
#include "haylen/3d/graphics/BehaviorCall3DClient.hpp"
#include "haylen/3d/graphics/BehaviorOperation3DClient.hpp"
#include "haylen/3d/graphics/BehaviorOperation3DProvider.hpp"
#include "haylen/3d/graphics/BehaviorOperations3DClient.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/BehaviorModel.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"

namespace haylen::graphics3d {

// The registry of the contract through which a plugin of any language adds the operations of an extension to the behavior graphs of models.
class BehaviorOperations3DContractTest : public ::testing::Test {
  protected:
    using ValueType = BehaviorCall3DClient::ValueType;

    // An operation of a plugin that adds its amount to the number that the graph keeps for its node, moves the node of its reference there and follows its flow.
    class TallyOperation final : public BehaviorOperation3DProvider {
      public:
        [[nodiscard]] BehaviorOperation3DClient::Node create(HaylenSink sockets, const BehaviorOperation3DClient::Options& options) override {
            configuration = options.configuration;
            inputCount = options.inputs.size();
            if (refusal != HAYLEN_RESULT_OK) {
                throw core::ContractError(refusal, "The factor is too large.");
            }

            write(sockets, BehaviorOperation3DClient::SocketKind::Input, "amount", ValueType::Float);
            write(sockets, BehaviorOperation3DClient::SocketKind::Input, "node", ValueType::Ref);
            write(sockets, BehaviorOperation3DClient::SocketKind::Output, "result", ValueType::Float);
            write(sockets, BehaviorOperation3DClient::SocketKind::Entry, "in", {});
            write(sockets, BehaviorOperation3DClient::SocketKind::Flow, "out", {});
            return {.id = ++created, .stateCount = 1};
        }

        void evaluate(std::uint64_t, BehaviorCall3DClient) override {}

        void activate(std::uint64_t node, BehaviorCall3DClient call, const BehaviorOperation3DClient::Activation& activation) override {
            last = node;
            step = activation.step;
            reference = call.getInput(1).reference;
            call.setState(0, call.getState(0) + static_cast<std::int64_t>(call.getInput(0).numbers[0]));
            const auto total = static_cast<double>(call.getState(0));
            const std::array<double, 1> result{total};
            call.setOutput(0, {.type = ValueType::Float, .numbers = result});
            const std::array<double, 3> place{1.0, total, 0.0};
            call.setProperty(reference + "/translation", {.type = ValueType::Float3, .numbers = place});
            if (misuses) {
                misuse(call);
            }

            call.follow(0);
        }

        void destroy(std::uint64_t) noexcept override {
            ++destroyed;
        }

        std::string configuration;
        std::string reference;
        std::size_t inputCount = 0;
        HaylenResult refusal = HAYLEN_RESULT_OK;
        std::uint64_t created = 0;
        std::uint64_t last = 0;
        std::uint32_t step = 0;
        int destroyed = 0;
        bool misuses = false;

      private:
        static void write(HaylenSink sockets, BehaviorOperation3DClient::SocketKind kind, std::string_view id, ValueType type) {
            const HaylenGraphics3DBehaviorOperation3DSocket socket = BehaviorOperation3DClient::Socket::toC({.kind = kind, .id = id, .type = type});
            sockets.write(sockets.user, &socket);
        }

        // Every call that names a place or a type that the node did not declare fails and leaves the graph as it is.
        static void misuse(BehaviorCall3DClient call) {
            const std::array<double, 1> number{1.0};
            EXPECT_THROW(static_cast<void>(call.getInput(2)), core::ContractError);
            EXPECT_THROW(call.setOutput(1, {.type = ValueType::Float, .numbers = number}), core::ContractError);
            EXPECT_THROW(call.setOutput(0, {.type = ValueType::Int, .numbers = number}), core::ContractError);
            EXPECT_THROW(call.setOutput(0, {.type = ValueType::Float}), core::ContractError);
            EXPECT_THROW(call.follow(1), core::ContractError);
            EXPECT_THROW(call.resume(0), core::ContractError);
            EXPECT_THROW(static_cast<void>(call.getState(1)), core::ContractError);
            EXPECT_THROW(static_cast<void>(call.getProperty("/nodes/9/translation")), core::ContractError);
            EXPECT_THROW(call.setProperty("/nodes.length", {.type = ValueType::Int, .numbers = number}), core::ContractError);
            EXPECT_FALSE(call.delay(0, -1.0));
        }
    };

    [[nodiscard]] Graphics3DPlugin& graphics() {
        return app.engine().getService<Graphics3DPlugin>();
    }

    // Places a copy whose graph runs the operation, and keeps the results that it sends.
    [[nodiscard]] Behavior3D place() {
        const Model3D model = app.engine().getAssets().load<Model3D>("model3d", "custom.glb");
        root = graphics().instantiate(model, *tree, {}, {});
        const Behavior3D behavior(root.findComponent(graphics().getBehaviorType()));
        // clang-format off
        static_cast<void>(behavior.onEvent([this](const Behavior3D::Event& event) {
            results.push_back(event.values[0].getFloat());
        }, {.owner = lifetime.getLifetime()}));
        // clang-format on
        return behavior;
    }

    void run(const Behavior3D& behavior) {
        behavior.emit("go");
        app.frames(1);
        ASSERT_EQ(app.engine().getError(), nullptr) << app.engine().getError()->what();
    }

    TallyOperation tally;
    std::vector<double> results;
    core::LifetimeSource lifetime;
    test::EngineFixture app{test::BehaviorModel::getPackageFiles()};
    std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<nodes3d::NodeTree3D> tree = world->getTree<nodes3d::NodeTree3D>();
    nodes3d::Node3D root;
    BehaviorOperations3DClient operations = app.engine().getClient<BehaviorOperations3DClient>();
};

TEST_F(BehaviorOperations3DContractTest, RunsTheOperationOfAPlugin) {
    const HaylenHandle added = operations.add("VENDOR_test", "test/run", tally.getClient(), test::Owners::make(app.engine()));
    EXPECT_THROW(operations.add("VENDOR_test", "test/run", tally.getClient(), test::Owners::make(app.engine())), core::ContractError);
    EXPECT_THROW(operations.add("VENDOR_test", "run", tally.getClient(), test::Owners::make(app.engine())), core::ContractError);

    const Behavior3D behavior = place();
    run(behavior);
    run(behavior);
    EXPECT_EQ(results, (std::vector<double>{3.0, 6.0}));
    EXPECT_EQ(tally.configuration, R"({"factor":[2]})");
    EXPECT_EQ(tally.inputCount, 2U);
    EXPECT_EQ(tally.reference, "/nodes/1");
    EXPECT_EQ(tally.last, 1U);
    EXPECT_EQ(tally.step, 0U);
    EXPECT_EQ(root.find("House/Door").getPosition().y, 6.0F);

    root.destroy();
    app.frames(1);
    EXPECT_EQ(tally.destroyed, 1);
    operations.remove(added);
    EXPECT_THROW(operations.remove(added), core::ContractError);
}

// The nodes of an operation that left do nothing more, and nothing calls the object of the plugin again.
TEST_F(BehaviorOperations3DContractTest, LeavesWithTheOwnerThatAddedIt) {
    const core::LifetimesClient lifetimes = app.engine().getClient<core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({});
    operations.add("VENDOR_test", "test/run", tally.getClient(), owner);
    const Behavior3D behavior = place();
    run(behavior);
    lifetimes.end(owner);
    run(behavior);
    EXPECT_EQ(results, std::vector<double>{3.0});
    root.destroy();
    app.frames(1);
    EXPECT_EQ(tally.destroyed, 0);
    EXPECT_EQ(graphics().getBehaviorOperations().find("VENDOR_test", "test/run"), nullptr);
}

TEST_F(BehaviorOperations3DContractTest, RefusesWhatANodeDidNotDeclare) {
    operations.add("VENDOR_test", "test/run", tally.getClient(), test::Owners::make(app.engine()));
    tally.misuses = true;
    run(place());
    EXPECT_EQ(results, std::vector<double>{3.0});
}

// An operation that does not know a configuration leaves its node without effect, and one that finds a broken rule stops the graph with its sentence.
TEST_F(BehaviorOperations3DContractTest, AnswersForTheConfigurationOfANode) {
    operations.add("VENDOR_test", "test/run", tally.getClient(), test::Owners::make(app.engine()));
    tally.refusal = HAYLEN_RESULT_UNSUPPORTED;
    const Behavior3D silent = place();
    run(silent);
    EXPECT_EQ(silent.getProblem(), "");
    EXPECT_TRUE(results.empty());

    root.destroy();
    app.frames(1);
    tally.refusal = HAYLEN_RESULT_INVALID;
    const Behavior3D broken = place();
    app.frames(1);
    EXPECT_NE(broken.getProblem().find("The factor is too large."), std::string::npos) << broken.getProblem();
}

} // namespace haylen::graphics3d
