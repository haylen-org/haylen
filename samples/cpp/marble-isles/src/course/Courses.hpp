#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <string_view>
#include <vector>

#include "course/Course.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/SceneLoad.hpp"

namespace haylen::physics3d {
class Backend3D;
}

namespace marble {

// The courses of the package, which it adds to the assets as a type of their own, `course`. So a course loads as any asset does: a worker reads its file and builds its shapes, and the frames go on. It is a plugin of the app, so every scene finds it as a service of the engine.
class Courses final : public haylen::core::Plugin {
  public:
    static constexpr std::string_view kService = "marble.courses.Courses";

    void define(haylen::core::PluginDefinition& definition) override;
    void start(haylen::core::Engine& engine) override;

    // Holds the load of a scene until a course and what every course shares are ready.
    static void preload(haylen::core::SceneLoad& load, std::size_t index);

    // Loads a course while the scene goes on, and calls back once it is ready, unless the owner ended by then.
    void preload(std::size_t index, std::function<void()> ready, haylen::core::Lifetime owner) const;

    // A course that a preload brought.
    [[nodiscard]] std::shared_ptr<const Course> get(std::size_t index) const;

  private:
    using Manager = haylen::assets::Manager;

    static constexpr std::string_view kType = "course";

    [[nodiscard]] static std::shared_ptr<Course> read(const Manager::Request& request, const haylen::physics3d::Backend3D& backend);
    [[nodiscard]] static std::vector<Manager::Dependency> listDependencies(const Course& course);
    [[nodiscard]] static std::shared_ptr<Course> finish(std::shared_ptr<Course> course, Manager& assets);

    HaylenObject physicsObject{};
    haylen::core::Engine* app = nullptr;
};

} // namespace marble
