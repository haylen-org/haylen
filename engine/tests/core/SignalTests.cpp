#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

#include "haylen/core/ConnectionScope.hpp"
#include "haylen/core/FrameQueue.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/Signal.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::core {

TEST(SignalTest, EmitsToConnectedSlotsInOrder) {
    Signal<int> signal;
    std::vector<int> received;
    Connection first = signal.connect([&](int value) { received.push_back(value); });
    Connection second = signal.connect([&](int value) { received.push_back(value * 10); });

    signal.emit(2);
    EXPECT_EQ(received, (std::vector<int>{2, 20}));
    EXPECT_EQ(signal.size(), 2U);

    first.disconnect();
    EXPECT_FALSE(first.isConnected());
    signal.emit(3);
    EXPECT_EQ(received.back(), 30);
    EXPECT_EQ(signal.size(), 1U);

    signal.clear();
    EXPECT_TRUE(signal.empty());
    EXPECT_FALSE(second.isConnected());
}

TEST(SignalTest, SlotsMayDisconnectThemselvesWhileEmitting) {
    Signal<> signal;
    int calls = 0;
    Connection connection;
    // clang-format off
    connection = signal.connect([&] {
        ++calls;
        connection.disconnect();
    });
    // clang-format on

    signal.emit();
    signal.emit();
    EXPECT_EQ(calls, 1);
}

// A connection becomes scoped only where the code says so, since the scope disconnects it.
TEST(SignalTest, ScopedConnectionDisconnectsOnDestruction) {
    static_assert(!std::is_convertible_v<Connection, ScopedConnection>);
    Signal<> signal;
    int calls = 0;
    {
        ScopedConnection scoped(signal.connect([&] { ++calls; }));
        ScopedConnection moved = std::move(scoped);
        EXPECT_TRUE(moved.isConnected());
        EXPECT_FALSE(scoped.isConnected());
        signal.emit();
    }

    signal.emit();
    EXPECT_EQ(calls, 1);

    ScopedConnection reassigned(signal.connect([&] { ++calls; }));
    reassigned = ScopedConnection(signal.connect([&] { calls += 10; }));
    signal.emit();
    EXPECT_EQ(calls, 11);
    reassigned.disconnect();
    EXPECT_TRUE(signal.empty());
}

// A slot that owns the connection of another slot of the same signal disconnects it as the signal lets go of it, which leaves the signal whole.
TEST(SignalTest, LetsGoOfSlotsThatOwnConnectionsOfTheSameSignal) {
    Signal<> signal;
    int calls = 0;
    auto inner = std::make_shared<ScopedConnection>(signal.connect([&calls] { calls += 10; }));
    Connection outer = signal.connect([inner, &calls] { ++calls; });
    inner.reset();

    signal.emit();
    EXPECT_EQ(calls, 11);

    outer.disconnect();
    EXPECT_TRUE(signal.empty());
    signal.emit();
    EXPECT_EQ(calls, 11);
}

// Thousands of enemies listen for the end of a wave, and each one that dies lets go of what its listener holds at once, whatever the list of the signal keeps for later.
TEST(SignalTest, EveryListenerLetsGoAsItEnds) {
    Signal<> signal;
    const auto held = std::make_shared<int>(0);
    std::vector<Connection> connections;
    for (int index = 0; index < 1000; ++index) {
        connections.push_back(signal.connect([held] { ++*held; }));
    }

    for (std::size_t index = 0; index < connections.size(); index += 3) {
        connections[index].disconnect();
    }

    EXPECT_EQ(signal.size(), 666U);
    EXPECT_EQ(held.use_count(), 667);
    signal.emit();
    EXPECT_EQ(*held, 666);

    const Connection late = signal.connect([held] { ++*held; }, {.priority = 1});
    for (Connection& connection : connections) {
        connection.disconnect();
    }

    EXPECT_EQ(signal.size(), 1U);
    EXPECT_EQ(held.use_count(), 2);
    signal.clear();
    EXPECT_TRUE(signal.empty());
    EXPECT_FALSE(late.isConnected());
}

// Listeners that leave one after the other move the list a few times and not once each, which the blocks that a move of the list takes show.
TEST(SignalTest, ManyListenersLeaveWithoutMovingTheListForEach) {
    Signal<> signal;
    std::vector<Connection> connections;
    for (int index = 0; index < 1000; ++index) {
        connections.push_back(signal.connect([] {}));
    }

    const test::AllocationTracker tracker;
    for (Connection& connection : connections) {
        connection.disconnect();
    }

    EXPECT_LT(tracker.getAllocations(), 100U);
    EXPECT_TRUE(signal.empty());
}

TEST(SignalTest, ConnectionsEndWithAClearOrTheSignal) {
    Connection cleared;
    Connection destroyed;
    {
        Signal<> signal;
        cleared = signal.connect([] {});
        destroyed = signal.connect([] {});
        signal.clear();
        EXPECT_FALSE(cleared.isConnected());
        destroyed = signal.connect([] {});
        EXPECT_TRUE(destroyed.isConnected());
    }

    EXPECT_FALSE(destroyed.isConnected());
}

TEST(SignalTest, SkipsSlotsDisconnectedDuringAnEmit) {
    Signal<> signal;
    std::vector<std::string> calls;
    Connection second;
    // clang-format off
    signal.connect([&] {
        calls.emplace_back("first");
        second.disconnect();
    });
    // clang-format on

    second = signal.connect([&] { calls.emplace_back("second"); });
    signal.emit();
    EXPECT_EQ(calls, std::vector<std::string>{"first"});
}

TEST(SignalTest, ConnectionOutlivingSignalIsSafe) {
    Connection connection;
    {
        Signal<> signal;
        connection = signal.connect([] {});
    }

    connection.disconnect();
    EXPECT_FALSE(connection.isConnected());
}

TEST(SignalTest, OrdersSlotsByPriority) {
    Signal<> signal;
    std::vector<std::string> calls;
    signal.connect([&] { calls.emplace_back("normal"); });
    signal.connect([&] { calls.emplace_back("late"); }, {.priority = -5});
    signal.connect([&] { calls.emplace_back("early"); }, {.priority = 10});
    signal.connect([&] { calls.emplace_back("normal second"); });
    signal.emit();
    EXPECT_EQ(calls, (std::vector<std::string>{"early", "normal", "normal second", "late"}));
}

TEST(SignalTest, SlotsConnectedWhileEmittingWaitForTheNextEmit) {
    Signal<> signal;
    std::vector<std::string> calls;
    // clang-format off
    signal.connect([&] {
        calls.emplace_back("outer");
        if (calls.size() == 1) {
            signal.connect([&] { calls.emplace_back("inner"); }, {.priority = 100});
        }
    });
    // clang-format on

    signal.emit();
    EXPECT_EQ(calls, std::vector<std::string>{"outer"});
    signal.emit();
    EXPECT_EQ(calls, (std::vector<std::string>{"outer", "inner", "outer"}));
    EXPECT_EQ(signal.size(), 2U);
}

TEST(SignalTest, OnceSlotsRunASingleTime) {
    Signal<int> signal;
    int total = 0;
    const Connection once = signal.connect([&](int value) { total += value; }, {.once = true});
    signal.emit(3);
    signal.emit(4);
    EXPECT_EQ(total, 3);
    EXPECT_FALSE(once.isConnected());
    EXPECT_TRUE(signal.empty());

    // A once slot may also disconnect its own connection while it runs.
    Connection self;
    // clang-format off
    self = signal.connect([&](int value) {
        total += value;
        self.disconnect();
    }, {.once = true});
    // clang-format on

    const Connection copy = self;
    signal.emit(5);
    signal.emit(6);
    EXPECT_EQ(total, 8);
    EXPECT_FALSE(copy.isConnected());
    EXPECT_TRUE(signal.empty());
}

TEST(SignalTest, BlocksTheSignalOrOneSlot) {
    Signal<> signal;
    int first = 0;
    int second = 0;
    Connection connection = signal.connect([&] { ++first; });
    signal.connect([&] { ++second; });

    connection.setBlocked(true);
    EXPECT_TRUE(connection.isBlocked());
    signal.emit();
    EXPECT_EQ(first, 0);
    EXPECT_EQ(second, 1);

    connection.setBlocked(false);
    signal.setBlocked(true);
    EXPECT_TRUE(signal.isBlocked());
    signal.emit();
    EXPECT_EQ(first + second, 1);
    EXPECT_EQ(signal.getEmissionCount(), 2U);

    signal.setBlocked(false);
    signal.emit();
    EXPECT_EQ(first + second, 3);
}

TEST(SignalTest, SlotsOfADestroyedOwnerDisconnect) {
    Signal<> signal;
    int calls = 0;
    core::LifetimeSource owner;
    const Connection connection = signal.connect([&] { ++calls; }, {.owner = owner.getLifetime()});
    signal.emit();
    owner.end();
    EXPECT_EQ(signal.getStaleCount(), 1U);
    signal.emit();
    EXPECT_EQ(calls, 1);
    EXPECT_FALSE(connection.isConnected());
    EXPECT_EQ(signal.getStaleCount(), 0U);
}

TEST(SignalTest, DeferredSlotsRunWhenTheQueueFlushes) {
    FrameQueue queue;
    Signal<const std::string&, int> signal;
    std::vector<std::string> received;
    signal.connect([&](const std::string& text, int number) { received.push_back(text + std::to_string(number)); }, {.queue = &queue});
    Connection dropped = signal.connect([&](const std::string&, int) { received.emplace_back("dropped"); }, {.queue = &queue});

    std::string text = "a";
    signal.emit(text, 1);
    text = "changed";
    dropped.disconnect();
    EXPECT_TRUE(received.empty());
    EXPECT_EQ(queue.size(), 2U);

    queue.flush();
    EXPECT_EQ(received, std::vector<std::string>{"a1"});

    // A deferred once slot still runs its single call after the emit disconnected it.
    received.clear();
    signal.connect([&](const std::string& value, int number) { received.push_back("once " + value + std::to_string(number)); }, {.once = true, .queue = &queue});
    signal.emit("b", 2);
    signal.emit("c", 3);
    queue.flush();
    EXPECT_EQ(received, (std::vector<std::string>{"b2", "once b2", "c3"}));

    Signal<int&> mutableSignal;
    EXPECT_THROW(static_cast<void>(mutableSignal.connect([](int&) {}, {.queue = &queue})), std::logic_error);
    EXPECT_THROW(static_cast<void>(signal.connect({})), std::invalid_argument);
}

// A class holds a signal that passes the class itself, which every compiler accepts while the class is not complete yet.
TEST(SignalTest, AClassHoldsASignalOfItself) {
    struct Door {
        Signal<Door&> opened;
        int openings = 0;
    };
    Door door;
    door.opened.connect([](Door& opened) { ++opened.openings; });
    door.opened.emit(door);
    EXPECT_EQ(door.openings, 1);

    FrameQueue queue;
    EXPECT_THROW(static_cast<void>(door.opened.connect([](Door&) {}, {.queue = &queue})), std::logic_error);
}

TEST(SignalTest, ErrorsLeaveTheSignalUsable) {
    Signal<> signal;
    int calls = 0;
    signal.connect([] { throw std::runtime_error("slot failed"); });
    signal.connect([&] { ++calls; }, {.priority = -1});
    EXPECT_THROW(signal.emit(), std::runtime_error);
    signal.connect([&] { calls += 10; }, {.priority = 5});
    EXPECT_THROW(signal.emit(), std::runtime_error);
    EXPECT_EQ(calls, 10);
    EXPECT_EQ(signal.size(), 3U);
}

TEST(ConnectionScopeTest, EndsEveryConnectionItHolds) {
    Signal<> signal;
    int calls = 0;
    ConnectionScope scope;
    scope.add(signal.connect([&] { ++calls; }));
    scope.add(signal.connect([&] { ++calls; }));
    signal.emit();
    EXPECT_EQ(calls, 2);
    EXPECT_EQ(scope.size(), 2U);

    scope.clear();
    EXPECT_TRUE(scope.empty());
    signal.emit();
    EXPECT_EQ(calls, 2);

    // A scope keeps working after a clear, and a moved scope takes its connections along.
    scope.add(signal.connect([&] { ++calls; }));
    ConnectionScope moved = std::move(scope);
    signal.emit();
    EXPECT_EQ(calls, 3);
    moved = ConnectionScope();
    signal.emit();
    EXPECT_EQ(calls, 3);
}

TEST(ConnectionScopeTest, DropsFinishedConnectionsAsItGrows) {
    Signal<> signal;
    ConnectionScope scope;
    for (int index = 0; index < 200; ++index) {
        Connection connection = signal.connect([] {}, {.once = true});
        scope.add(connection);
        signal.emit();
    }

    EXPECT_LT(scope.size(), 100U);
}

TEST(FrameQueueTest, RunsCallsPostedFromAnyThreadOnFlush) {
    FrameQueue queue;
    std::vector<int> order;
    queue.post([&] { order.push_back(1); });
    std::thread worker([&queue, &order] { queue.post([&order] { order.push_back(2); }); });
    worker.join();
    // clang-format off
    queue.post([&] {
        order.push_back(3);
        queue.post([&] { order.push_back(4); });
    });
    // clang-format on

    queue.flush();
    EXPECT_EQ(order, (std::vector<int>{1, 2, 3}));
    EXPECT_EQ(queue.size(), 1U);
    queue.flush();
    EXPECT_EQ(order.back(), 4);

    queue.post([] { throw std::runtime_error("first"); });
    queue.post([&] { order.push_back(5); });
    EXPECT_THROW(queue.flush(), std::runtime_error);
    EXPECT_EQ(order.back(), 5);

    queue.post([&] { order.push_back(6); });
    queue.clear();
    queue.flush();
    EXPECT_EQ(order.back(), 5);
}

} // namespace haylen::core
