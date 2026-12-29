#pragma once

#include <cstddef>
#include <memory>
#include <string_view>

#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/ui/NavigationStack.hpp"
#include "scenes/Backdrop.hpp"

namespace marble {

// The title and the choice of a course, two pages of one stack over the chosen course.
class MenuScene final : public haylen::core::Scene, public std::enable_shared_from_this<MenuScene> {
  public:
    // Starts at the title, or at the choice of a course for a player who comes back from one.
    MenuScene(std::size_t first, bool fromCourse) noexcept : course(first), startsWithCourses(fromCourse) {}

    void load(haylen::core::Engine& engine, haylen::core::SceneLoad& context) override;
    void enter(haylen::core::Engine& engine, const haylen::core::Variant& parameters) override;
    void update(haylen::core::Engine& engine, float seconds) override;
    void render(haylen::core::Engine& engine) override;

  private:
    void choose(haylen::core::Engine& engine, std::string_view id);
    void openCourses(haylen::core::Engine& engine);

    // Flies over another course once it loaded, and over the one before it until then.
    void turnTo(haylen::core::Engine& engine, std::size_t next);

    std::size_t course = 0;
    bool startsWithCourses = false;
    std::unique_ptr<Backdrop> backdrop;

    // Ends the wait for a course that the player turned past before it loaded.
    haylen::core::LifetimeSource turning;
    std::shared_ptr<haylen::ui::NavigationStack> pages;
};

} // namespace marble
