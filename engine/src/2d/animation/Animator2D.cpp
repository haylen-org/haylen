#include "haylen/2d/animation/Animator2D.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

namespace haylen::animation2d {

Animator2D::Animator2D(std::shared_ptr<Pose2D> animatedPose) : pose(std::move(animatedPose)) {
    if (!pose) {
        throw std::invalid_argument("An animator needs the pose it animates.");
    }
}

Animator2D::Layer& Animator2D::getLayer(std::size_t index) {
    if (index >= kMaxLayers) {
        throw std::out_of_range("An animator has at most " + std::to_string(kMaxLayers) + " layers.");
    }

    if (index >= layers.size()) {
        layers.resize(index + 1);
    }

    return layers[index];
}

void Animator2D::play(std::string_view clip, const PlayOptions& options) {
    if (!(options.fade >= 0.0F)) {
        throw std::invalid_argument("A fade lasts zero seconds or more.");
    }

    auto player = std::make_unique<ClipPlayer2D>(pose->getSkeletonPointer(), clip, ClipPlayer2D::Options{.loop = options.loop});
    Layer& layer = getLayer(options.layer);
    layer.previous = options.fade > 0.0F ? std::move(layer.current) : nullptr;
    layer.current = std::move(player);
    layer.fade = 0.0F;
    layer.fadeDuration = options.fade;
}

void Animator2D::stop(std::size_t layer) {
    if (layer < layers.size()) {
        layers[layer] = Layer{.weight = layers[layer].weight};
    }
}

void Animator2D::setLayerWeight(std::size_t layer, float value) {
    getLayer(layer).weight = std::clamp(value, 0.0F, 1.0F);
}

float Animator2D::getLayerWeight(std::size_t layer) const {
    return layer < layers.size() ? layers[layer].weight : 1.0F;
}

std::string_view Animator2D::getLayerClip(std::size_t layer) const {
    return layer < layers.size() && layers[layer].current ? std::string_view(layers[layer].current->getClip().name) : std::string_view();
}

float Animator2D::getLayerTime(std::size_t layer) const {
    return layer < layers.size() && layers[layer].current ? layers[layer].current->getTime() : 0.0F;
}

float Animator2D::getLayerElapsed(std::size_t layer) const {
    return layer < layers.size() && layers[layer].current ? layers[layer].current->getElapsed() : 0.0F;
}

void Animator2D::setLayerTime(std::size_t layer, float time) {
    if (layer < layers.size() && layers[layer].current) {
        layers[layer].current->setTime(time);
    }
}

// A layer that crossfades samples both clips over the pose before the layer, and the pose becomes their blend by the share of the fade, mixed in by the weight of the layer.
void Animator2D::sample() {
    pose->setRest();
    for (const Layer& layer : layers) {
        if (!layer.current || layer.weight <= 0.0F) {
            continue;
        }

        const float mix = layer.previous && layer.fadeDuration > 0.0F ? std::min(1.0F, layer.fade / layer.fadeDuration) : 1.0F;
        if (mix >= 1.0F) {
            layer.current->sample(*pose, layer.weight);
            continue;
        }

        pose->save(before);
        layer.previous->sample(*pose, 1.0F);
        pose->save(faded);
        pose->restore(before);
        layer.current->sample(*pose, 1.0F);
        pose->blend(before, faded, mix, layer.weight);
    }

    pose->computeWorldTransforms();
}

void Animator2D::update(float deltaSeconds) {
    // Listeners may play other clips and update the animator again, so the events of an update wait in a list of their own that the next update reuses, pointing into the clips of the skeleton, which outlive every player.
    std::vector<Passed> found = std::move(passed);
    found.clear();
    for (Layer& layer : layers) {
        if (!layer.current) {
            continue;
        }

        const bool completes = layer.current->advance(deltaSeconds);
        const Clip2D& clip = layer.current->getClip();
        for (const std::size_t event : layer.current->getPassed()) {
            found.push_back({.event = &clip.events[event], .clip = &clip});
        }

        if (completes) {
            found.push_back({.clip = &clip, .time = layer.current->getTime()});
        }

        if (layer.previous) {
            (void)layer.previous->advance(deltaSeconds);
            layer.fade += deltaSeconds;
            if (layer.fade >= layer.fadeDuration) {
                layer.previous.reset();
            }
        }
    }

    sample();
    for (const Passed& entry : found) {
        if (entry.event != nullptr) {
            eventFired.emit(*entry.event);
        } else {
            completed.emit({.time = entry.time, .name = entry.clip->name});
        }
    }

    found.clear();
    passed = std::move(found);
}

bool Animator2D::isPlaying() const noexcept {
    return std::ranges::any_of(layers, [](const Layer& layer) { return layer.current && (!layer.current->isFinished() || layer.previous); });
}

bool Animator2D::StateGraphTarget::hasClip(std::string_view name) const {
    return animator->getPose().getSkeleton().findClip(name) != nullptr;
}

float Animator2D::StateGraphTarget::getTime() const {
    return animator->getLayerTime(layer);
}

float Animator2D::StateGraphTarget::getElapsed() const {
    return animator->getLayerElapsed(layer);
}

float Animator2D::StateGraphTarget::getCycleDuration() const {
    const Clip2D* clip = animator->getPose().getSkeleton().findClip(animator->getLayerClip(layer));
    return clip != nullptr ? clip->duration : 0.0F;
}

void Animator2D::StateGraphTarget::play(const std::string& clip, float share, float fade) {
    animator->play(clip, {.layer = layer, .fade = fade});
    animator->setLayerTime(layer, share * getCycleDuration());
}

} // namespace haylen::animation2d
