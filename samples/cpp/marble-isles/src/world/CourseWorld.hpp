#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <vector>

#include "course/Course.hpp"
#include "course/CourseData.hpp"
#include "course/Way.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/math/Vec2.hpp"
#include "world/Checkpoint.hpp"
#include "world/Clouds.hpp"
#include "world/Coins.hpp"
#include "world/CourseEvent.hpp"
#include "world/Effects.hpp"
#include "world/Fixture.hpp"
#include "world/Gate.hpp"
#include "world/Marble.hpp"
#include "world/Scenery.hpp"
#include "world/Stage.hpp"

namespace marble {

// A course with everything on it. It moves the marble and the fixtures in steps, and tells what the marble met.
class CourseWorld final {
  public:
    CourseWorld(haylen::core::Engine& engine, std::shared_ptr<const Course> source);

    // Moves the world one step of the physics, with the marble steered toward a direction of the world.
    void step(haylen::math::Vec2 direction, float seconds);
    void update(float seconds, float blend);

    // Puts the marble at a checkpoint before it rolled there, counted from 1.
    void startAt(std::size_t checkpoint);

    // Puts the marble back at the last checkpoint that it passed.
    void bringBack();
    void hop();

    [[nodiscard]] const CourseData& getData() const noexcept {
        return data;
    }
    [[nodiscard]] Stage& getStage() noexcept {
        return stage;
    }
    [[nodiscard]] const Marble& getMarble() const noexcept {
        return marble;
    }
    [[nodiscard]] const Way& getWay() const noexcept {
        return way;
    }

    haylen::core::Signal<const CourseEvent&> events;

  private:
    // The meters under the way at which the marble counts as fallen.
    static constexpr float kFall = 5.0F;

    void addFixtures();
    void hearContacts();
    void checkPlaces();
    void finish();

    std::shared_ptr<const Course> course;
    const CourseData& data;
    Way way;
    Stage stage;
    Scenery scenery;
    Clouds clouds;
    Marble marble;
    Coins coins;
    Gate gate;
    Effects effects;
    std::vector<std::unique_ptr<Fixture>> fixtures;
    std::vector<std::unique_ptr<Checkpoint>> checkpoints;
    CourseData::Place comeback;
    bool falling = false;
    bool finished = false;
};

} // namespace marble
