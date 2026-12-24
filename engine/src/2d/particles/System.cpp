#include "haylen/2d/particles/System.hpp"

#include <algorithm>
#include <stdexcept>

#include "haylen/core/JobSystem.hpp"

namespace haylen::particles2d {

System::System(const Effect& effect, std::uint64_t seed, const std::shared_ptr<GpuSimulation2D>& gpu) {
    if (!effect.isComposite()) {
        parts.push_back({.emitter = std::make_shared<Emitter>(effect.config, seed, gpu)});
        return;
    }

    for (std::size_t index = 0; index < effect.parts.size(); ++index) {
        const Effect::Part& part = effect.parts[index];
        parts.push_back({.name = part.name, .offset = part.offset, .scale = part.scale, .emitter = std::make_shared<Emitter>(part.config, seed + index * 977U, gpu)});
    }

    place();
}

void System::place() noexcept {
    for (const Part& part : parts) {
        const math::Vec2 offset{mirrored ? -part.offset.x : part.offset.x, part.offset.y};
        part.emitter->position = position + offset.rotated(rotation) * scale;
        part.emitter->scale = scale * part.scale;
        part.emitter->rotation = rotation;
        part.emitter->mirrored = mirrored;
    }
}

void System::setPosition(math::Vec2 value) noexcept {
    position = value;
    place();
}

void System::setX(float value) noexcept {
    setPosition({value, position.y});
}

void System::setY(float value) noexcept {
    setPosition({position.x, value});
}

void System::setScale(float value) noexcept {
    scale = value;
    place();
}

void System::setRotation(float value) noexcept {
    rotation = value;
    place();
}

void System::setMirrored(bool value) noexcept {
    mirrored = value;
    place();
}

void System::hold() {
    place();

    for (const Part& part : parts) {
        part.emitter->hold();
    }
}

void System::update(float deltaSeconds) {
    advance(deltaSeconds, nullptr);
}

void System::update(float deltaSeconds, core::JobSystem& jobs) {
    advance(deltaSeconds, &jobs);
}

// Every emitter is asked, so their programs compile side by side, and the parts of an effect hold their time together until all of them run.
void System::advance(float deltaSeconds, core::JobSystem* jobs) {
    place();

    bool waiting = false;
    for (const Part& part : parts) {
        waiting = part.emitter->isWaiting() || waiting;
    }

    for (const Part& part : parts) {
        if (waiting) {
            part.emitter->hold();
        } else {
            part.emitter->advance(deltaSeconds, jobs);
        }
    }
}

void System::draw(graphics2d::Renderer2D& renderer) const {
    for (const Part& part : parts) {
        part.emitter->draw(renderer);
    }
}

void System::restart() {
    place();

    for (const Part& part : parts) {
        part.emitter->restart();
    }
}

void System::clear() noexcept {
    for (const Part& part : parts) {
        part.emitter->clear();
    }
}

std::size_t System::getCount() const noexcept {
    std::size_t count = 0;
    for (const Part& part : parts) {
        count += part.emitter->getCount();
    }

    return count;
}

bool System::isAlive() const noexcept {
    return std::any_of(parts.begin(), parts.end(), [](const Part& part) { return part.emitter->isAlive(); });
}

bool System::isEmitting() const noexcept {
    return std::any_of(parts.begin(), parts.end(), [](const Part& part) { return part.emitter->emitting; });
}

void System::setEmitting(bool value) {
    for (const Part& part : parts) {
        part.emitter->emitting = value;
    }
}

const std::shared_ptr<Emitter>& System::getEmitter(std::size_t index) const {
    if (index >= parts.size()) {
        throw std::out_of_range("The particle system has no emitter at that index.");
    }

    return parts[index].emitter;
}

const std::string& System::getName(std::size_t index) const {
    if (index >= parts.size()) {
        throw std::out_of_range("The particle system has no emitter at that index.");
    }

    return parts[index].name;
}

std::shared_ptr<Emitter> System::findEmitter(std::string_view name) const {
    const auto found = std::find_if(parts.begin(), parts.end(), [name](const Part& part) { return part.name == name; });
    return found != parts.end() ? found->emitter : nullptr;
}

} // namespace haylen::particles2d
