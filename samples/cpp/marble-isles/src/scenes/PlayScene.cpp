#include "scenes/PlayScene.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "app/Progress.hpp"
#include "app/Sounds.hpp"
#include "course/CourseList.hpp"
#include "course/Courses.hpp"
#include "haylen/2d/graphics/SceneTransition2D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/Ui.hpp"
#include "play/Lens.hpp"
#include "scenes/MenuScene.hpp"
#include "ui/Nodes.hpp"
#include "ui/PausePage.hpp"
#include "ui/ResultPage.hpp"
#include "ui/SettingsPage.hpp"

namespace marble {

using haylen::core::Engine;
using haylen::graphics2d::SceneTransition2D;
using haylen::math::Color;
using haylen::math::Vec3;
using haylen::ui::Presentation;
using haylen::ui::Ui;
using Cue = Sounds::Cue;
using Kind = CourseEvent::Kind;

void PlayScene::load(Engine&, haylen::core::SceneLoad& context) {
    context.preload("run");
    Courses::preload(context, course);
}

void PlayScene::build(Engine& owner) {
    world = std::make_unique<CourseWorld>(owner, owner.getService<Courses>().get(course));
    if (first > 0) {
        world->startAt(first);
    }

    camera = std::make_unique<ChaseCamera>(world->getStage(), world->getWay(), world->getMarble().getPosition());
    controls = std::make_unique<Controls>(owner);
    run.emplace(world->getData().coins.size(), world->getData().par);
    world->events.connect([this](const CourseEvent& event) { hear(event); });
}

void PlayScene::enter(Engine& owner, const haylen::core::Variant&) {
    build(owner);
    hud = std::make_unique<Hud>(owner, shared_from_this());
    hud->pausePressed.connect([this] { pauseRun(); });
    hud->say(Nodes::text("play.start"), 3.0F);
    owner.getService<Sounds>().playMusic("play");

    // The back button of a phone or a remote pauses the run in place of leaving the app.
    owner.setBackLeavesApp(false);
    owner.getEvents().on<Engine::AppBackground>([this](const Engine::AppBackground&, haylen::core::EventBus::Event&) { pauseRun(); }, {.owner = getLifetime()});
}

void PlayScene::exit(Engine& owner) {
    owner.getService<Sounds>().roll(0.0F);
    owner.setBackLeavesApp(true);
}

// A run waits while a dialog lies over it.
bool PlayScene::isWaiting() const noexcept {
    return dialog != nullptr && !dialog->isDismissed();
}

void PlayScene::fixedUpdate(Engine&, float seconds) {
    if (!isWaiting()) {
        world->step(camera->toWorld(controls->getDirection()), seconds);
    }
}

void PlayScene::update(Engine& owner, float seconds) {
    keepScreenOn(!isWaiting());
    if (isWaiting()) {
        owner.getService<Sounds>().roll(0.0F);
        return;
    }

    controls->read();
    if (controls->getDirection().getLength() > 0.1F && !finished) {
        run->start();
    }
    if (controls->isHopping()) {
        world->hop();
    }

    run->update(seconds);
    sinceCoin += seconds;
    world->update(seconds, static_cast<float>(owner.getClock().getInterpolation()));
    camera->update(world->getMarble().getShownPosition(), controls->getLook(), Lens::getAspect(owner), seconds);
    hud->show(*run);
    hud->update(seconds);
    soundRolling();
    moveFall(seconds);
    moveResult(seconds);

    if (controls->isPausing() && !finished) {
        pauseRun();
    }
}

void PlayScene::render(Engine& owner) {
    owner.getService<haylen::graphics3d::Renderer3D>().render(world->getStage().getView(), camera->getCamera());
}

// A gamepad does not keep the screen awake, so a run does, and a dialog over it leaves the screen to the system.
void PlayScene::keepScreenOn(bool value) {
    if (!value) {
        screenOn.disconnect();
    } else if (!screenOn.isConnected()) {
        screenOn = getEngine().getWindow().addKeepScreenOn(getLifetime(), {});
    }
}

// What happens on the course.

void PlayScene::hear(const CourseEvent& event) {
    Sounds& sounds = getEngine().getService<Sounds>();
    switch (event.kind) {
    case Kind::CoinTaken:
        takeCoin();
        break;
    case Kind::Bumped:
        sounds.play(Cue::Bump);
        break;
    case Kind::Landed:
        sounds.play(Cue::Land, event.strength);
        break;
    case Kind::CheckpointPassed:
        sounds.play(Cue::Checkpoint);
        hud->say(Nodes::text("play.checkpoint"), 1.6F);
        break;
    case Kind::Fallen:
        sounds.play(Cue::Fall);
        falling = 0.0F;
        break;
    case Kind::Finished:
        sounds.play(Cue::Finish);
        run->stop();
        finished = 0.0F;
        break;
    }
}

// Coins that follow each other quickly climb a scale.
void PlayScene::takeCoin() {
    coinStreak = sinceCoin < 1.2F ? std::min(coinStreak + 1, 11) : 0;
    sinceCoin = 0.0F;
    run->takeCoin();
    getEngine().getService<Sounds>().play(Cue::Coin, 0.8F, std::pow(2.0F, static_cast<float>(coinStreak) / 12.0F));
}

// The clouds close over a marble that fell, and open again over the last checkpoint.
void PlayScene::moveFall(float seconds) {
    if (!falling) {
        return;
    }

    const float before = *falling;
    falling = before + seconds;
    if (before < kFallTime && *falling >= kFallTime) {
        bringBack();
    }

    hud->cover(*falling < kFallTime ? *falling / kFallTime * 1.3F : 1.0F - (*falling - kFallTime) / 0.35F);
    if (*falling > kFallTime + 0.35F) {
        falling.reset();
    }
}

void PlayScene::bringBack() {
    world->bringBack();
    camera->cut(world->getMarble().getPosition());
}

// The pause shows the course behind it, so a fall ends at once, with the marble over the last checkpoint and no cloud before it.
void PlayScene::endFall() {
    if (!falling) {
        return;
    }

    if (*falling < kFallTime) {
        bringBack();
        world->update(0.0F, 1.0F);
        camera->update(world->getMarble().getShownPosition(), 0.0F, Lens::getAspect(getEngine()), 0.0F);
    }

    falling.reset();
    hud->cover(0.0F);
}

void PlayScene::moveResult(float seconds) {
    if (!finished) {
        return;
    }

    const float before = *finished;
    finished = before + seconds;
    if (before < kResultWait && *finished >= kResultWait) {
        showResult();
    }
}

void PlayScene::soundRolling() {
    const Marble& marble = world->getMarble();
    const float share = marble.isGrounded() && !finished ? std::min(marble.getVelocity().getLength() / kLoudSpeed, 1.0F) : 0.0F;
    getEngine().getService<Sounds>().roll(share < 0.04F ? 0.0F : share);
}

// What the player chooses.

void PlayScene::pauseRun() {
    if (!isWaiting() && !finished) {
        endFall();
        open(std::make_shared<PausePage>(getEngine()), true);
    }
}

void PlayScene::showResult() {
    // Only a run from the start of the course counts.
    const bool isFastest = first == 0 && getEngine().getService<Progress>().add(CourseList::kNames.at(course), *run);
    open(std::make_shared<ResultPage>(getEngine(), *run, isFastest, CourseList::hasNext(course)), false);
}

void PlayScene::open(const std::shared_ptr<Page>& page, bool dismissible) {
    page->chosen.connect([this](std::string_view id) { choose(id); });
    dialog = getEngine().getService<Ui>().getNavigation().present(page, {.style = std::string(Presentation::kDialog), .dismissible = dismissible});
}

void PlayScene::choose(std::string_view id) {
    if (id == "resume") {
        dialog->dismiss();
    } else if (id == "settings") {
        static_cast<void>(getEngine().getService<Ui>().getNavigation().present(std::make_shared<SettingsPage>(getEngine()), {.style = std::string(Presentation::kDialog)}));
    } else if (id == "restart") {
        restart(course);
    } else if (id == "next") {
        restart(course + 1);
    } else if (id == "leave") {
        leave();
    }
}

void PlayScene::restart(std::size_t next) {
    dialog->dismiss();
    getEngine().getService<haylen::core::SceneManager>().replace(std::make_shared<PlayScene>(next), {.transition = SceneTransition2D::fade(0.5F, Color::white())});
}

void PlayScene::leave() {
    dialog->dismiss();
    getEngine().getService<haylen::core::SceneManager>().replace(std::make_shared<MenuScene>(course, true), {.transition = SceneTransition2D::fade(0.5F, Color::white())});
}

} // namespace marble
