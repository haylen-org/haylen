#include "course/Courses.hpp"

#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "course/CourseList.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/physics/Backend3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/core/Json.hpp"

namespace marble {

using haylen::core::Json;
using haylen::graphics3d::Model3D;
using haylen::physics3d::Backend3D;
using haylen::physics3d::CollisionShape3D;
using haylen::physics3d::Physics3DPlugin;

void Courses::define(haylen::core::PluginDefinition& definition) {
    definition.setId("marble.courses");
    definition.setName("Courses of Haylen Marble");
    definition.setVersion("1.0.0");
    definition.require(Physics3DPlugin::kService, physicsObject);
    definition.provide(*this);
}

void Courses::start(haylen::core::Engine& engine) {
    app = &engine;
    Manager& assets = engine.getAssets();

    // The decoder runs on a worker and the finalizer on the frame thread, once the assets that the course names arrived. The decoder holds the physics backend itself, which makes shapes on any thread, while only the frame thread asks the plugin which one the app takes.
    // clang-format off
    assets.addType<std::shared_ptr<const Course>, std::shared_ptr<Course>, Course>({
        .name = std::string(kType),
        .normalize = [](const Json&) { return Json::object(); },
        .decode = [backend = engine.getService<Physics3DPlugin>().getBackends().getSelected().shared_from_this()](Manager::Request& request) { return read(request, *backend); },
        .finalize = [&assets](std::shared_ptr<Course> course, const Manager::Request&) { return finish(std::move(course), assets); },
        .view = [](std::shared_ptr<Course> course) { return std::shared_ptr<const Course>(std::move(course)); },
        .dependencies = [](const std::shared_ptr<Course>& course, const Manager::Request&) { return listDependencies(*course); },
    }, getLifetime());
    // clang-format on
}

void Courses::preload(haylen::core::SceneLoad& load, std::size_t index) {
    load.preload("world");
    load.preload(CourseList::kNames.at(index));
}

void Courses::preload(std::size_t index, std::function<void()> ready, haylen::core::Lifetime owner) const {
    // clang-format off
    app->getAssets().preload(CourseList::kNames.at(index), {}, [ready = std::move(ready)](const std::vector<haylen::assets::Manager::GroupFailure>& failures) {
        if (!failures.empty()) {
            throw std::runtime_error(failures.front().describe());
        }

        ready();
    }, std::move(owner));
    // clang-format on
}

std::shared_ptr<const Course> Courses::get(std::size_t index) const {
    return app->getAssets().load<std::shared_ptr<const Course>>(kType, std::format("courses/{}.json", CourseList::kNames.at(index)));
}

std::shared_ptr<Course> Courses::read(const Manager::Request& request, const Backend3D& backend) {
    auto course = std::make_shared<Course>();
    course->data = CourseData::read({request.bytes.begin(), request.bytes.end()}, request.path);

    const auto document = haylen::gltf::GltfReader3D::read(*request.package, std::format("courses/{}-solid.glb", course->data.name));
    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        course->surfaces.push_back({.name = document.nodes[node].name, .shape = backend.createShape({.geometry = CollisionShape3D::Mesh::fromGltf(document, node)})});
    }

    return course;
}

std::vector<Courses::Manager::Dependency> Courses::listDependencies(const Course& course) {
    const std::string& name = course.data.name;
    return {
        {.type = "model3d", .path = std::format("courses/{}.glb", name), .options = Json::object()},
        {.type = "texture", .path = std::format("courses/{}-path.png", name), .options = {{"colorSpace", "linear"}, {"filter", "linear"}, {"wrap", "clamp"}}},
    };
}

std::shared_ptr<Course> Courses::finish(std::shared_ptr<Course> course, Manager& assets) {
    const std::vector<Manager::Dependency> parts = listDependencies(*course);
    course->islands = assets.load<Model3D>(parts[0].type, parts[0].path, parts[0].options);
    course->path = assets.load<haylen::graphics::Texture>(parts[1].type, parts[1].path, parts[1].options);
    return course;
}

} // namespace marble
