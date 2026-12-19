#include <gtest/gtest.h>

#include <initializer_list>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/input/FilterProvider.hpp"
#include "haylen/input/FiltersClient.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/platform/Event.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::input {

// The filters that plugins add through `haylen.input.Filters`, which hear the input of the player as it arrives and keep what they take, and every press they took, from the input, the UI and the app.
class FiltersTest : public ::testing::Test {
  protected:
    // A filter of a remote that takes the key `f1` and the first finger that touches the screen, and records what reaches it.
    class Remote final : public FilterProvider {
      public:
        bool filter(const FilterClient::Input& input) override {
            const std::string subject = input.key.empty() ? std::to_string(input.touch) : std::string(input.key);
            heard.push_back(std::string(core::EnumNames<EventType>::name(input.type)) + " " + subject);
            if (failing) {
                throw std::runtime_error("The remote failed.");
            }

            return input.key == "f1" || (input.type == EventType::TouchBegan && input.touch == 1);
        }

        std::vector<std::string> heard;
        bool failing = false;
    };

    void SetUp() override {
        engine = &fixture.engine();
        filters = FiltersClient(engine->findObject(core::Names::intern(FiltersClient::kName)));
        lifetimes = core::LifetimesClient(engine->findObject(core::Names::intern(core::LifetimesClient::kName)));
        owner = lifetimes.create({.parent = 0, .next = nullptr});
        engine->getService<Input>().listen([this](const platform::Event& event) { heard.push_back(event); }, listening.getLifetime());
    }

    void TearDown() override {
        lifetimes.end(owner);
    }

    void key(platform::Event::Type type, Key pressed) {
        engine->handleEvent({.type = type, .key = pressed});
    }

    void touch(platform::Event::Type type, std::initializer_list<platform::TouchPoint> points) {
        platform::Event event{.type = type};
        for (const platform::TouchPoint& point : points) {
            event.touches[event.touchCount++] = point;
        }

        engine->handleEvent(event);
    }

    std::vector<platform::Event> heard;
    core::LifetimeSource listening;
    Remote remote;
    test::EngineFixture fixture;
    core::Engine* engine = nullptr;
    FiltersClient filters;
    core::LifetimesClient lifetimes;
    HaylenOwner owner{};
};

// A key that the filter takes never reaches the state of the input or the listeners, and its release follows it there, while the keys it leaves reach the app.
TEST_F(FiltersTest, KeepsTheKeysItTakesFromTheApp) {
    static_cast<void>(filters.add(remote.getClient(), owner));
    key(platform::Event::Type::KeyDown, Key::F1);
    key(platform::Event::Type::KeyDown, Key::A);
    EXPECT_FALSE(engine->getService<Input>().isKeyDown(Key::F1));
    EXPECT_TRUE(engine->getService<Input>().isKeyDown(Key::A));

    key(platform::Event::Type::KeyUp, Key::F1);
    key(platform::Event::Type::KeyUp, Key::A);
    fixture.frames(1);

    EXPECT_EQ(remote.heard, (std::vector<std::string>{"keyDown f1", "keyDown a", "keyUp f1"}));
    ASSERT_EQ(heard.size(), 2U);
    EXPECT_EQ(heard[0].key, Key::A);
    EXPECT_EQ(heard[1].type, platform::Event::Type::KeyUp);
}

// A filter that takes one finger keeps its moves and its end, and the app receives the other fingers alone.
TEST_F(FiltersTest, TakesOneFingerAndLeavesTheOthersToTheApp) {
    static_cast<void>(filters.add(remote.getClient(), owner));
    touch(platform::Event::Type::TouchBegan, {{.id = 1, .position = {10.0F, 10.0F}, .changed = true}});
    touch(platform::Event::Type::TouchBegan, {{.id = 1, .position = {10.0F, 10.0F}, .changed = false}, {.id = 2, .position = {50.0F, 50.0F}, .changed = true}});
    touch(platform::Event::Type::TouchMoved, {{.id = 1, .position = {20.0F, 10.0F}, .changed = true}, {.id = 2, .position = {50.0F, 50.0F}, .changed = false}});
    touch(platform::Event::Type::TouchEnded, {{.id = 1, .position = {20.0F, 10.0F}, .changed = true}, {.id = 2, .position = {50.0F, 50.0F}, .changed = false}});
    fixture.frames(1);

    EXPECT_EQ(remote.heard, (std::vector<std::string>{"touchBegan 1", "touchBegan 2", "touchMoved 1", "touchEnded 1"}));
    ASSERT_EQ(heard.size(), 1U);
    ASSERT_EQ(heard[0].touchCount, 1U);
    EXPECT_EQ(heard[0].touches[0].id, 2U);
    EXPECT_EQ(engine->getService<Input>().getTouches().size(), 1U);
}

// A filter removed while it holds a press keeps the release of that press from the app, and later presses reach the app.
TEST_F(FiltersTest, KeepsThePressOfARemovedFilterUntilItIsReleased) {
    const HaylenHandle added = filters.add(remote.getClient(), owner);
    key(platform::Event::Type::KeyDown, Key::F1);
    filters.remove(added);
    key(platform::Event::Type::KeyUp, Key::F1);
    key(platform::Event::Type::KeyDown, Key::F1);
    fixture.frames(1);

    ASSERT_EQ(heard.size(), 1U);
    EXPECT_EQ(heard[0].type, platform::Event::Type::KeyDown);
    EXPECT_TRUE(engine->getService<Input>().isKeyDown(Key::F1));
}

// A filter that fails lets the input reach the app, and its failure shows on the error screen.
TEST_F(FiltersTest, LetsTheInputPassWhenAFilterFails) {
    remote.failing = true;
    static_cast<void>(filters.add(remote.getClient(), owner));
    key(platform::Event::Type::KeyDown, Key::F1);

    EXPECT_TRUE(engine->getService<Input>().isKeyDown(Key::F1));
    ASSERT_NE(engine->getError(), nullptr);
    EXPECT_NE(std::string(engine->getError()->what()).find("The remote failed."), std::string::npos);
}

} // namespace haylen::input
