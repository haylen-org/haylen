#include "haylen/2d/particles/ParticleSystem2D.hpp"

#include <algorithm>
#include <stdexcept>

#include "haylen/core/JobSystem.hpp"

namespace haylen::particles2d {

ParticleSystem2D::ParticleSystem2D(const ParticleEffect2D& effect, std::uint64_t seed, const std::shared_ptr<GpuSimulation2D>& gpu) {
    if (!effect.isComposite()) {
        parts.push_back({.emitter = std::make_shared<ParticleEmitter2D>(effect.config, seed, gpu)});
        return;
    }

    for (std::size_t index = 0; index < effect.parts.size(); ++index) {
        const ParticleEffect2D::Part& part = effect.parts[index];
        parts.push_back({.name = part.name, .offset = part.offset, .scale = part.scale, .emitter = std::make_shared<ParticleEmitter2D>(part.config, seed + index * 977U, gpu)});
    }

    place();
}

void ParticleSystem2D::place() noexcept {
    for (const Part& part : parts) {
        const math::Vec2 offset{mirrored ? -part.offset.x : part.offset.x, part.offset.y};
        part.emitter->position = position + offset.rotated(rotation) * scale;
        part.emitter->scale = scale * part.scale;
        part.emitter->rotation = rotation;
        part.emitter->mirrored = mirrored;
    }
}

void ParticleSystem2D::setPosition(math::Vec2 value) noexcept {
    position = value;
    place();
}

void ParticleSystem2D::setX(float value) noexcept {
    setPosition({value, position.y});
}

void ParticleSystem2D::setY(float value) noexcept {
    setPosition({position.x, value});
}

void ParticleSystem2D::setScale(float value) noexcept {
    scale = value;
    place();
}

void ParticleSystem2D::setRotation(float value) noexcept {
    rotation = value;
    place();
}

void ParticleSystem2D::setMirrored(bool value) noexcept {
    mirrored = value;
    place();
}

void ParticleSystem2D::hold() {
    place();

    for (const Part& part : parts) {
        part.emitter->hold();
    }
}

void ParticleSystem2D::carry(float turn) noexcept {
    place();

    for (const Part& part : parts) {
        part.emitter->carry(turn);
    }
}

// An emitter beside the middle of the system goes around it.
bool ParticleSystem2D::isSameTurned() const noexcept {
    return std::ranges::all_of(parts, [](const Part& part) { return part.offset.isZero() && part.emitter->isSameTurned(); });
}

bool ParticleSystem2D::turnsWhole() const noexcept {
    return std::ranges::all_of(parts, [](const Part& part) { return part.emitter->turnsWhole() || (part.offset.isZero() && part.emitter->isSameTurned()); });
}

bool ParticleSystem2D::isEndless() const noexcept {
    return std::ranges::all_of(parts, [](const Part& part) { return part.emitter->isEndless() || !part.emitter->isAlive(); });
}

float ParticleSystem2D::getSettleSeconds() const noexcept {
    float longest = 0.0F;
    for (const Part& part : parts) {
        longest = std::max(longest, part.emitter->getSettleSeconds());
    }

    return longest;
}

std::uint64_t ParticleSystem2D::getChanges() const noexcept {
    std::uint64_t changes = 0;
    for (const Part& part : parts) {
        changes += part.emitter->changes;
    }

    return changes;
}

void ParticleSystem2D::update(float deltaSeconds) {
    advance(deltaSeconds, nullptr);
}

void ParticleSystem2D::update(float deltaSeconds, core::JobSystem& jobs) {
    advance(deltaSeconds, &jobs);
}

// Every emitter is asked, so their programs compile side by side, and the parts of an effect hold their time together until all of them run.
void ParticleSystem2D::advance(float deltaSeconds, core::JobSystem* jobs) {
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

void ParticleSystem2D::draw(graphics2d::Renderer2D& renderer) const {
    for (const Part& part : parts) {
        part.emitter->draw(renderer);
    }
}

void ParticleSystem2D::restart() {
    place();

    for (const Part& part : parts) {
        part.emitter->restart();
    }
}

void ParticleSystem2D::clear() noexcept {
    for (const Part& part : parts) {
        part.emitter->clear();
    }
}

std::optional<math::Rect2D> ParticleSystem2D::getDrawnArea() const {
    math::Rect2D area;
    for (const Part& part : parts) {
        const std::optional<math::Rect2D> drawn = part.emitter->getDrawnArea();
        if (!drawn) {
            return std::nullopt;
        }

        if (!drawn->isEmpty()) {
            area = area.isEmpty() ? *drawn : area.merged(*drawn);
        }
    }

    return area;
}

std::size_t ParticleSystem2D::getCount() const noexcept {
    std::size_t count = 0;
    for (const Part& part : parts) {
        count += part.emitter->getCount();
    }

    return count;
}

bool ParticleSystem2D::isAlive() const noexcept {
    return std::any_of(parts.begin(), parts.end(), [](const Part& part) { return part.emitter->isAlive(); });
}

bool ParticleSystem2D::isEmitting() const noexcept {
    return std::any_of(parts.begin(), parts.end(), [](const Part& part) { return part.emitter->emitting; });
}

void ParticleSystem2D::setEmitting(bool value) {
    for (const Part& part : parts) {
        part.emitter->emitting = value;
    }
}

const std::shared_ptr<ParticleEmitter2D>& ParticleSystem2D::getEmitter(std::size_t index) const {
    if (index >= parts.size()) {
        throw std::out_of_range("The particle system has no emitter at that index.");
    }

    return parts[index].emitter;
}

const std::string& ParticleSystem2D::getName(std::size_t index) const {
    if (index >= parts.size()) {
        throw std::out_of_range("The particle system has no emitter at that index.");
    }

    return parts[index].name;
}

std::shared_ptr<ParticleEmitter2D> ParticleSystem2D::findEmitter(std::string_view name) const {
    const auto found = std::find_if(parts.begin(), parts.end(), [name](const Part& part) { return part.name == name; });
    return found != parts.end() ? found->emitter : nullptr;
}

} // namespace haylen::particles2d
