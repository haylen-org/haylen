#include <gtest/gtest.h>

#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/BackendRegistry.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/LifetimeSource.hpp"

namespace haylen::core {

class BackendRegistryTest : public ::testing::Test {
  protected:
    class Solver final {
      public:
        explicit Solver(std::string value) : name(std::move(value)) {}

        [[nodiscard]] std::string_view getName() const noexcept {
            return name;
        }

      private:
        std::string name;
    };

    class Solvers final : public BackendRegistry<Solver> {
      public:
        Solvers() : BackendRegistry<Solver>({.kind = "solver", .takers = "new puzzles", .missing = "No solver backend runs."}) {}
    };

    // The sentence of a call that fails, or an empty text for one that does not.
    [[nodiscard]] static std::string failureOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    [[nodiscard]] std::string getSelectedName() const {
        return std::string(registry.getSelected()->getName());
    }

    Solvers registry;
};

TEST_F(BackendRegistryTest, SelectsTheFirstBackendUntilAnotherIsSelected) {
    EXPECT_EQ(failureOf([this] { static_cast<void>(registry.getSelected()); }), "No solver backend runs.");

    registry.add(std::make_shared<Solver>("plain"), {});
    registry.add(std::make_shared<Solver>("acme"), {});
    EXPECT_EQ(getSelectedName(), "plain");
    EXPECT_EQ(registry.getNames(), (std::vector<std::string>{"acme", "plain"}));

    registry.select("acme");
    EXPECT_EQ(getSelectedName(), "acme");
    EXPECT_EQ(registry.get("plain")->getName(), "plain");
    EXPECT_FALSE(registry.contains("other"));
}

TEST_F(BackendRegistryTest, RefusesNoBackendASecondOneOfANameAndAnUnknownName) {
    registry.add(std::make_shared<Solver>("plain"), {});
    EXPECT_EQ(failureOf([this] { registry.add(nullptr, {}); }), "The registry of the solver backends needs a backend to add.");
    EXPECT_EQ(failureOf([this] { registry.add(std::make_shared<Solver>("plain"), {}); }), "A solver backend named \"plain\" is registered already.");
    EXPECT_EQ(failureOf([this] { static_cast<void>(registry.get("acme")); }), "No solver backend is named \"acme\". The registered backends are \"plain\".");
    EXPECT_EQ(failureOf([this] { registry.select("acme"); }), "No solver backend is named \"acme\". The registered backends are \"plain\".");
    EXPECT_EQ(getSelectedName(), "plain");
}

TEST_F(BackendRegistryTest, GivesTheChosenBackendOnceItIsAddedAndNoOtherOnceItLeaves) {
    registry.choose("acme");
    registry.add(std::make_shared<Solver>("plain"), {});
    const std::string missing = "The solver backend \"acme\" that new puzzles take is not registered. The registered backends are \"plain\".";
    EXPECT_EQ(failureOf([this] { static_cast<void>(registry.getSelected()); }), missing);

    LifetimeSource owner;
    registry.add(std::make_shared<Solver>("acme"), owner.getLifetime());
    EXPECT_EQ(getSelectedName(), "acme");

    // The end of the owner takes the backend out, while whoever got it before goes on with it.
    const std::shared_ptr<Solver> held = registry.getSelected();
    owner.end();
    EXPECT_FALSE(registry.contains("acme"));
    EXPECT_EQ(registry.getNames(), (std::vector<std::string>{"plain"}));
    EXPECT_EQ(failureOf([this] { static_cast<void>(registry.getSelected()); }), missing);
    EXPECT_EQ(held->getName(), "acme");

    // A backend of the name takes the place again, until its connection is disconnected.
    Connection connection = registry.add(std::make_shared<Solver>("acme"), {});
    EXPECT_EQ(getSelectedName(), "acme");
    connection.disconnect();
    EXPECT_EQ(failureOf([this] { static_cast<void>(registry.getSelected()); }), missing);
}

TEST_F(BackendRegistryTest, KeepsTheFirstBackendNamedOnceItLeft) {
    Connection connection = registry.add(std::make_shared<Solver>("plain"), {});
    registry.add(std::make_shared<Solver>("acme"), {});
    connection.disconnect();
    EXPECT_EQ(failureOf([this] { static_cast<void>(registry.getSelected()); }), "The solver backend \"plain\" that new puzzles take is not registered. The registered backends are \"acme\".");
}

} // namespace haylen::core
