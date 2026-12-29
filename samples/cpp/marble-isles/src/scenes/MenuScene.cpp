#include "scenes/MenuScene.hpp"

#include <string>

#include "app/Sounds.hpp"
#include "course/Courses.hpp"
#include "haylen/2d/graphics/SceneTransition2D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/Ui.hpp"
#include "scenes/PlayScene.hpp"
#include "ui/CoursesPage.hpp"
#include "ui/SettingsPage.hpp"
#include "ui/TitlePage.hpp"

namespace marble {

using haylen::core::Engine;
using haylen::core::Json;
using haylen::ui::NavigationTransition;
using haylen::ui::Presentation;
using haylen::ui::Ui;

void MenuScene::load(Engine&, haylen::core::SceneLoad& context) {
    context.preload("menu");
    Courses::preload(context, course);
}

void MenuScene::enter(Engine& engine, const haylen::core::Variant&) {
    backdrop = std::make_unique<Backdrop>(engine, course);
    engine.getService<Sounds>().playMusic("menu");

    Ui& ui = engine.getService<Ui>();
    const Json tree{{"kind", "stack"}, {"id", "pages"}, {"align", "stretch"}};
    const auto frame = ui.createGui(tree, haylen::ui::Placement::Safe);
    ui.mount(frame, {.scene = shared_from_this(), .owner = getLifetime()});

    const auto title = std::make_shared<TitlePage>(engine);
    title->chosen.connect([this, &engine](std::string_view id) { choose(engine, id); });
    pages = ui.getNavigation().createStack({.region = {.gui = frame, .node = "pages"}, .root = title});
    if (startsWithCourses) {
        openCourses(engine);
    }
}

void MenuScene::choose(Engine& engine, std::string_view id) {
    if (id == "play") {
        openCourses(engine);
    } else if (id == "settings") {
        static_cast<void>(engine.getService<Ui>().getNavigation().present(std::make_shared<SettingsPage>(engine), {.style = std::string(Presentation::kDialog)}));
    } else if (id == "quit") {
        engine.quit();
    }
}

void MenuScene::openCourses(Engine& engine) {
    const auto page = std::make_shared<CoursesPage>(engine, course);

    // clang-format off
    page->turned.connect([this, &engine](std::size_t next) { turnTo(engine, next); });
    page->chosen.connect([this, &engine](std::string_view id) {
        if (id == "back") {
            pages->pop();
            return;
        }

        const auto fade = haylen::graphics2d::SceneTransition2D::fade(0.6F, haylen::math::Color::white());
        engine.getService<haylen::core::SceneManager>().replace(std::make_shared<PlayScene>(course), {.transition = fade});
    });
    // clang-format on

    pages->push(page, {.effect = std::string(NavigationTransition::kFade)});
}

void MenuScene::turnTo(Engine& engine, std::size_t next) {
    course = next;
    turning.restart();
    engine.getService<Courses>().preload(course, [this, &engine] { backdrop = std::make_unique<Backdrop>(engine, course); }, turning.getLifetime());
}

void MenuScene::update(Engine&, float seconds) {
    backdrop->update(seconds);
}

void MenuScene::render(Engine&) {
    backdrop->render();
}

} // namespace marble
