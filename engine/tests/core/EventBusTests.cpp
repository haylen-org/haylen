#include <gtest/gtest.h>

#include <functional>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameQueue.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::core {

class EventBusTest : public ::testing::Test {
  protected:
    struct Damage {
        int amount = 0;

        static void describe(TypeBuilder<Damage>& type) {
            type.name("TestDamage").category(TypeDescriptor::Category::Event).field<&Damage::amount>("amount");
        }
    };

    struct Loaded {
        std::string name;

        static void describe(TypeBuilder<Loaded>& type) {
            type.name("TestLoaded").category(TypeDescriptor::Category::Event).field<&Loaded::name>("name");
        }
    };

    struct Settings {
        static void describe(TypeBuilder<Settings>& type) {
            type.name("TestSettings");
        }
    };

    struct Unregistered {};

    // Lets through the damage above the limit.
    [[nodiscard]] static std::function<bool(const EventBus::Event&)> amountAbove(int limit) {
        // clang-format off
        return [limit](const EventBus::Event& event) {
            const Damage* damage = event.get<Damage>();
            return damage != nullptr && damage->amount > limit;
        };
        // clang-format on
    }

    // Records its name and fails, as a listener of any event.
    [[nodiscard]] static auto failing(std::vector<std::string>& calls, std::string name) {
        // clang-format off
        return [&calls, name](auto&&...) {
            calls.push_back(name);
            throw std::runtime_error(name + " failed");
        };
        // clang-format on
    }

    void SetUp() override {
        registry.add<Damage>();
        registry.add<Loaded>();
        registry.add<Settings>();
    }

    TypeRegistry registry;
    FrameQueue queue;
    EventBus bus{registry, queue};
};

TEST_F(EventBusTest, DeliversEventsByPriorityAndChannel) {
    std::vector<std::string> calls;
    bus.on<Damage>([&](const Damage& damage, EventBus::Event& event) { calls.push_back("any " + std::string(event.getChannel()) + " " + std::to_string(damage.amount)); });
    bus.on<Damage>([&](const Damage&, EventBus::Event&) { calls.emplace_back("player"); }, {.channel = "player", .priority = 5});
    bus.on<Loaded>([&](const Loaded&, EventBus::Event&) { calls.emplace_back("loaded"); });

    EXPECT_FALSE(bus.emit(Damage{.amount = 3}, "player"));
    EXPECT_FALSE(bus.emit(Damage{.amount = 1}, "enemy"));
    EXPECT_EQ(calls, (std::vector<std::string>{"player", "any player 3", "any enemy 1"}));
}

TEST_F(EventBusTest, ListenersConsumeFilterAndRunOnce) {
    std::vector<std::string> calls;
    // clang-format off
    bus.on<Damage>([&](const Damage& damage, EventBus::Event& event) {
        calls.emplace_back("top");

        if (damage.amount < 0) {
            event.consume();
        }
    }, {.priority = 10});
    // clang-format on

    bus.on<Damage>([&](const Damage&, EventBus::Event&) { calls.emplace_back("bottom"); });
    bus.on<Damage>([&](const Damage&, EventBus::Event&) { calls.emplace_back("filtered"); }, {.once = true, .filter = amountAbove(5)});

    EXPECT_TRUE(bus.emit(Damage{.amount = -1}));
    EXPECT_FALSE(bus.emit(Damage{.amount = 1}));
    EXPECT_FALSE(bus.emit(Damage{.amount = 9}));
    EXPECT_FALSE(bus.emit(Damage{.amount = 9}));
    EXPECT_EQ(calls, (std::vector<std::string>{"top", "top", "bottom", "top", "bottom", "filtered", "top", "bottom"}));
}

// A scripting layer listens and emits through the descriptor of an event, which may have no C++ type, and reads the value it carries.
TEST_F(EventBusTest, ListensThroughTheDescriptorOfAnEvent) {
    const TypeDescriptor& declared = registry.add(TypeDescriptor::Definition{.name = "TestDeclared", .category = TypeDescriptor::Category::Event});
    int total = 0;
    // clang-format off
    bus.on(registry.get<Damage>(), [&](EventBus::Event& event) {
        const Damage* damage = event.get<Damage>();
        ASSERT_NE(damage, nullptr);
        EXPECT_EQ(event.get<Loaded>(), nullptr);
        EXPECT_EQ(&event.getType(), &registry.get<Damage>());
        total += damage->amount;
    });
    bus.on(declared, [&](EventBus::Event& event) {
        EXPECT_EQ(event.get<Damage>(), nullptr);
        total += *static_cast<const int*>(event.getValue()) * 100;
    });
    // clang-format on

    const int amount = 1;
    EXPECT_FALSE(bus.emit(Damage{.amount = 2}));
    EXPECT_FALSE(bus.emit(declared, &amount));
    EXPECT_EQ(total, 102);
}

TEST_F(EventBusTest, PostedEventsArriveWhenTheQueueFlushes) {
    const TypeDescriptor& declared = registry.add(TypeDescriptor::Definition{.name = "TestSaved", .category = TypeDescriptor::Category::Event});
    std::vector<std::string> received;
    bus.on(declared, [&](EventBus::Event& event) { received.push_back("saved " + *static_cast<const std::string*>(event.getValue())); });
    bus.on<Loaded>([&](const Loaded& loaded, EventBus::Event&) { received.push_back("loaded " + loaded.name); });

    // clang-format off
    std::thread worker([this, &declared] {
        bus.post(declared, std::string("slot1"));
        bus.post(Loaded{.name = "level"});
    });
    // clang-format on

    worker.join();
    EXPECT_TRUE(received.empty());
    queue.flush();
    EXPECT_EQ(received, (std::vector<std::string>{"saved slot1", "loaded level"}));
}

TEST_F(EventBusTest, OwnersClearAndStatistics) {
    int calls = 0;
    LifetimeSource owner;
    bus.on<Damage>([&](const Damage&, EventBus::Event&) { ++calls; }, {.owner = owner.getLifetime()});
    const Connection kept = bus.on<Damage>([&](const Damage&, EventBus::Event&) { calls += 10; });
    bus.emit(Damage{});
    owner.end();

    std::vector<EventBus::Topic> topics;
    bus.readTopics(topics);
    ASSERT_EQ(topics.size(), 1U);
    EXPECT_EQ(topics[0].name, "testDamage");
    EXPECT_EQ(topics[0].listeners, 2U);
    EXPECT_EQ(topics[0].emissions, 1U);
    EXPECT_EQ(topics[0].stale, 1U);

    bus.emit(Damage{});
    EXPECT_EQ(calls, 21);
    bus.clear();
    bus.emit(Damage{});
    EXPECT_EQ(calls, 21);
    EXPECT_FALSE(kept.isConnected());

    // A rejected listener leaves no event type behind in the statistics.
    EXPECT_THROW(static_cast<void>(bus.on<Loaded>({})), std::invalid_argument);
    bus.readTopics(topics);
    ASSERT_EQ(topics.size(), 1U);
    EXPECT_EQ(topics[0].name, "testDamage");
}

// An event of a C++ type or of a plugin is a fact that every listener hears, so a listener that fails keeps no other from hearing it, and the first failure reaches the emitter at the end. An event that a script declared, which the script runs as it calls it, stops at a failure.
TEST_F(EventBusTest, EventsOfCppTypesReachEveryListenerPastAFailure) {
    std::vector<std::string> calls;
    bus.on<Damage>(failing(calls, "first"), {.priority = 2});
    bus.on<Damage>(failing(calls, "second"), {.priority = 1});
    bus.on<Damage>([&](const Damage&, EventBus::Event&) { calls.emplace_back("third"); });

    try {
        bus.emit(Damage{});
        FAIL() << "The failure of a listener reaches the emitter.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), "first failed");
    }

    EXPECT_EQ(calls, (std::vector<std::string>{"first", "second", "third"}));

    const TypeDescriptor& published = registry.add(TypeDescriptor::Definition{.name = "maps.RegionChanged", .category = TypeDescriptor::Category::Event});
    calls.clear();
    bus.on(published, failing(calls, "failing"), {.priority = 1});
    bus.on(published, [&](EventBus::Event&) { calls.emplace_back("heard"); });
    EXPECT_THROW(static_cast<void>(bus.emit(published, nullptr)), std::runtime_error);
    EXPECT_EQ(calls, (std::vector<std::string>{"failing", "heard"}));

    const TypeDescriptor& declared = registry.add(TypeDescriptor::Definition{.name = "TestScripted", .category = TypeDescriptor::Category::Event, .origin = TypeDescriptor::Origin::Script});
    calls.clear();
    bus.on(declared, failing(calls, "failing"), {.priority = 1});
    bus.on(declared, [&](EventBus::Event&) { calls.emplace_back("skipped"); });
    EXPECT_THROW(static_cast<void>(bus.emit(declared, nullptr)), std::runtime_error);
    EXPECT_EQ(calls, (std::vector<std::string>{"failing"}));
}

TEST_F(EventBusTest, RefusesTypesThatAreNotRegisteredEvents) {
    EXPECT_THROW(static_cast<void>(bus.on<Unregistered>([](const Unregistered&, EventBus::Event&) {})), std::logic_error);
    EXPECT_THROW(static_cast<void>(bus.emit(Unregistered{})), std::logic_error);
    EXPECT_THROW(static_cast<void>(bus.on<Settings>([](const Settings&, EventBus::Event&) {})), std::invalid_argument);
}

// The listeners of the engine hear many events in every frame, so an emit to them allocates nothing, with channels, priorities, filters and consumption.
TEST_F(EventBusTest, EmitsWithoutAllocating) {
    int total = 0;
    bus.on<Damage>([&](const Damage& damage, EventBus::Event&) { total += damage.amount; }, {.priority = 5});
    bus.on<Damage>([&](const Damage& damage, EventBus::Event&) { total += damage.amount * 10; }, {.channel = "player"});
    bus.on<Damage>([&](const Damage&, EventBus::Event& event) { event.consume(); }, {.priority = -5, .filter = amountAbove(1)});
    bus.on<Damage>([&](const Damage&, EventBus::Event&) { total += 1000; }, {.priority = -10});

    const test::AllocationTracker tracker;
    for (int frame = 0; frame < 100; ++frame) {
        bus.emit(Damage{.amount = 1}, "player");
        bus.emit(Damage{.amount = 2}, "enemy");
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(total, 100 * (1 + 10 + 1000 + 2));
}

} // namespace haylen::core
