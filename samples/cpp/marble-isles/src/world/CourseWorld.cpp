#include "world/CourseWorld.hpp"

#include <algorithm>
#include <utility>

#include "world/Bumper.hpp"
#include "world/Fan.hpp"
#include "world/MovingDeck.hpp"
#include "world/Sky.hpp"
#include "world/Windmill.hpp"

namespace marble {

using haylen::math::Vec2;
using haylen::math::Vec3;
using haylen::physics3d::ContactEvent3D;
using Kind = CourseEvent::Kind;

CourseWorld::CourseWorld(haylen::core::Engine& engine, std::shared_ptr<const Course> source) : course(std::move(source)), data(course->data), way(data.way), stage(engine), scenery(stage, *course), clouds(stage, data), marble(stage, data.start.position + Vec3{0.0F, Marble::kRadius, 0.0F}, data.look), coins(stage, data.coins), gate(stage, data.gate), effects(stage), comeback(data.start) {
    Sky::light(stage, data.look);
    addFixtures();
    way.find(data.start.position);
}

void CourseWorld::addFixtures() {
    for (const CourseData::Deck& deck : data.decks) {
        fixtures.push_back(std::make_unique<MovingDeck>(stage, deck));
    }
    for (const CourseData::Place& bumper : data.bumpers) {
        fixtures.push_back(std::make_unique<Bumper>(stage, bumper));
    }
    for (const CourseData::Fan& fan : data.fans) {
        fixtures.push_back(std::make_unique<Fan>(stage, fan));
    }

    const auto mills = data.props.find("windmill");
    if (mills != data.props.end()) {
        for (const haylen::math::Mat4& mill : mills->second) {
            fixtures.push_back(std::make_unique<Windmill>(stage, mill));
        }
    }

    for (const CourseData::Place& checkpoint : data.checkpoints) {
        checkpoints.push_back(std::make_unique<Checkpoint>(stage, checkpoint));
    }

    const std::vector<haylen::math::Mat4> pads{data.start.getTransform(), data.gate.getTransform()};
    stage.addCopies(stage.loadModel("models/still/pad"), pads);
}

void CourseWorld::step(Vec2 direction, float seconds) {
    for (const auto& fixture : fixtures) {
        fixture->step(seconds);
    }

    if (!finished) {
        marble.steer(direction, seconds);
    }

    stage.getPhysics().step(seconds);
    if (finished || falling) {
        return;
    }

    hearContacts();
    checkPlaces();
}

void CourseWorld::hearContacts() {
    for (const ContactEvent3D& contact : stage.getPhysics().getContactBegins()) {
        const bool isFirst = contact.first == marble.getBody();
        if (!isFirst && contact.second != marble.getBody()) {
            continue;
        }

        const auto& other = isFirst ? contact.second : contact.first;
        const bool isThrown = std::ranges::any_of(fixtures, [&](const auto& fixture) { return fixture->touch(other, marble); });
        if (isThrown) {
            effects.play(Effects::Kind::Bump, contact.points[0].point);
            events.emit({.kind = Kind::Bumped});
        } else if (contact.speed > 2.0F) {
            effects.play(Effects::Kind::Dust, marble.getPosition() - Vec3{0.0F, Marble::kRadius, 0.0F});
            events.emit({.kind = Kind::Landed, .strength = std::min(contact.speed / 9.0F, 1.0F)});
        }
    }
}

void CourseWorld::checkPlaces() {
    const Vec3 position = marble.getPosition();
    way.follow(position);

    for (const Vec3 coin : coins.take(position)) {
        effects.play(Effects::Kind::Coin, coin);
        events.emit({.kind = Kind::CoinTaken});
    }

    for (const auto& checkpoint : checkpoints) {
        if (checkpoint->pass(position)) {
            comeback = checkpoint->getPlace();
            effects.play(Effects::Kind::Checkpoint, comeback.position + Vec3{0.0F, 0.6F, 0.0F});
            events.emit({.kind = Kind::CheckpointPassed});
        }
    }

    if (gate.holds(position)) {
        finish();
    } else if (position.y < way.getPoint().y - kFall) {
        falling = true;
        events.emit({.kind = Kind::Fallen});
    }
}

void CourseWorld::finish() {
    finished = true;
    marble.setFrozen(true);
    marble.setVisible(false);
    gate.flare();
    effects.play(Effects::Kind::Finish, gate.getCenter() - data.gate.getForward() * 0.7F);
    events.emit({.kind = Kind::Finished});
}

void CourseWorld::startAt(std::size_t checkpoint) {
    comeback = checkpoints.at(checkpoint - 1)->getPlace();
    bringBack();
}

void CourseWorld::bringBack() {
    falling = false;
    marble.place(comeback.position + Vec3{0.0F, Marble::kRadius + 0.6F, 0.0F});
    way.find(comeback.position);
    effects.play(Effects::Kind::Return, marble.getPosition());
}

void CourseWorld::hop() {
    if (!finished && !falling && marble.hop()) {
        effects.play(Effects::Kind::Dust, marble.getPosition() - Vec3{0.0F, Marble::kRadius, 0.0F});
    }
}

void CourseWorld::update(float seconds, float blend) {
    marble.update(blend);
    for (const auto& fixture : fixtures) {
        fixture->update(seconds, blend);
    }
    for (const auto& checkpoint : checkpoints) {
        checkpoint->update(seconds);
    }

    coins.update(seconds);
    gate.update(seconds);
    effects.update(seconds);
    clouds.update(seconds);
}

} // namespace marble
