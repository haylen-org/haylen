#include "2d/animation/AnimatorComponent2D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/VariantJson.hpp"
#include "haylen/animation/Playhead.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::animation2d {

AnimatorComponent2D::AnimatorComponent2D(core::TypeRegistry& types, const animation::AnimationPlugin& animationPlugin) : ComponentType(types.add<Entry>()), animation(animationPlugin) {}

void AnimatorComponent2D::Entry::describe(core::TypeBuilder<Entry>& type) {
    const core::TypeDescriptor::PropertyOptions saved{.flags = {.serialize = true, .inspect = true}};
    type.name("AnimatorComponent2D");
    type.defaults();
    type.property<&Entry::getClip, &Entry::setClip>("clip", saved);
    type.property<&Entry::getTime, &Entry::setTime>("time", {.flags = saved.flags, .unit = "seconds"});
    type.property<&Entry::getSpeed, &Entry::setSpeed>("speed", saved);
    type.property<&Entry::getLoop, &Entry::setLoop>("loop", saved);
    type.property<&Entry::isPaused, &Entry::setPaused>("paused", saved);
    type.property<&Entry::isHolding, &Entry::setHolding>("holding", saved);
}

AnimatorComponent2D::Target AnimatorComponent2D::find(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    auto& pool = static_cast<Pool&>(place.pool);
    return {.pool = pool, .entry = pool.at(place.index)};
}

core::Connection AnimatorComponent2D::listen(const nodes::Component& component, std::string_view event, nodes::ComponentEvents::Slot slot, nodes::ComponentEvents::Options options) const {
    Animator2D animator(component);
    const animation::AnimatorEvent kind = nodes::ComponentEvents::read<animation::AnimatorEvent>(*this, event);
    // clang-format off
    auto typed = [slot = std::move(slot)](const animation::Event& fired) {
        slot(core::Variant::fromMap({{"name", core::Variant::of(fired.name)}, {"time", core::Variant::of(fired.time)}, {"data", core::VariantJson::fromJson(fired.data)}}));
    };
    // clang-format on
    auto typedOptions = nodes::ComponentEvents::convert<const animation::Event&>(std::move(options));
    return kind == animation::AnimatorEvent::Event ? animator.onEvent(std::move(typed), std::move(typedOptions)) : animator.onComplete(std::move(typed), std::move(typedOptions));
}

std::unique_ptr<nodes::ComponentPool> AnimatorComponent2D::createPool(nodes::NodeTree&) const {
    return std::make_unique<Pool>(*this, queue);
}

void AnimatorComponent2D::startPhase(nodes::Phase, float seconds) const {
    core::FailureList failures;
    std::vector<std::shared_ptr<Blending>> asked = std::exchange(queue->blends, {});
    for (const std::shared_ptr<Blending>& blending : asked) {
        failures.attempt([&blending, seconds] { runBlend(*blending, seconds); });
    }

    asked.clear();
    queue->blends = std::move(asked);
    failures.raise();
}

// A blend that its animator replaced, or whose animator left, while a blend node ran asks nothing more and changes no layer.
void AnimatorComponent2D::runBlend(Blending& blending, float deltaSeconds) {
    if (blending.entry == nullptr) {
        return;
    }

    const Entry& asker = *blending.entry;
    if (blending.node.lifetime.isEnded()) {
        throw std::logic_error(std::format("The blend node \"{}\" left its registry while the animator of \"{}\" still blended with it. Remove a blend node once the animators that blend with it ended.", blending.node.name, asker.node.getPath()));
    }

    blending.node.client.evaluate({.tree = asker.node.getTree().getKey(), .node = asker.node.getKey(), .parameter = asker.blendParameter, .deltaSeconds = asker.isHeld() ? 0.0F : deltaSeconds, .count = static_cast<std::uint32_t>(blending.weights.size()), .weights = blending.view.handle()});
    if (blending.entry == nullptr) {
        return;
    }

    Entry& entry = *blending.entry;
    for (std::size_t index = 0; index < blending.weights.size(); ++index) {
        const float weight = blending.weights[index];
        const std::string& name = entry.blend->layers[index];
        if (!(weight >= 0.0F && weight <= 1.0F)) {
            throw std::logic_error(std::format("The blend node \"{}\" gave the layer \"{}\" the weight {}, while a weight is from 0 to 1.", blending.node.name, name, weight));
        }

        Layer& layer = entry.getLayer(name);
        layer.settings.weight = weight;
        layer.target = weight;
        layer.rate = 0.0F;
    }
}

// A track of a plugin may run code of the app, which may give an animator another skeleton or remove it, so nothing walks the animators or their tracks while the tracks take their values. A track that a plugin removes meanwhile hears nothing more, and an animator that still plays it fails in its next update. A track that fails keeps no other from its value.
void AnimatorComponent2D::finishPhase(nodes::Phase, float) const {
    core::FailureList failures;
    queue->writingTracks.clear();
    std::swap(queue->writingTracks, queue->trackValues);
    for (const TrackValue& written : queue->writingTracks) {
        const animation::AnimationPlugin::Track& track = (*written.tracks)[written.channel];
        if (written.listeners->alive && !track.lifetime.isEnded()) {
            failures.attempt([&] { track.client.apply({.tree = written.node.getTree().getKey(), .node = written.node.getKey(), .target = written.skeleton->getChannels()[written.channel].target, .value = written.value}); });
        }
    }

    queue->writingTracks.clear();
    failures.raise();
}

// A listener may add events for the next delivery, so the delivery walks the events that waited when it began.
void AnimatorComponent2D::deliverEvents() const {
    queue->delivering.clear();
    std::swap(queue->delivering, queue->pending);
    for (const Pending& pending : queue->delivering) {
        if (!pending.listeners->alive) {
            continue;
        }

        if (pending.event != nullptr) {
            pending.listeners->eventFired.emit(*pending.event);
        } else {
            pending.listeners->completed.emit({.time = pending.time, .name = pending.clip->name});
        }
    }

    queue->delivering.clear();
}

void AnimatorComponent2D::applyModifiers() const {
    queue->modifying.clear();
    std::swap(queue->modifying, queue->modified);
    core::FailureList failures;
    for (const std::shared_ptr<ModifierStack2D>& modifiers : queue->modifying) {
        failures.attempt([&modifiers] { modifiers->run(); });
    }

    queue->modifying.clear();
    failures.raise();
}

void AnimatorComponent2D::Playback::stop() noexcept {
    player.reset();
    leaving.clear();
}

animation::LeavingClips<AnimatorComponent2D::LeavingClip> AnimatorComponent2D::Playback::takeLeaving(const animation::StateGraph::Fade& given) {
    if (!(given.seconds > 0.0F) || !player) {
        return {};
    }

    auto last = std::make_unique<ClipPlayer2D>(player->getSkeleton(), player->getClip().name, ClipPlayer2D::Options{});
    last->restore(player->save());
    last->setPaused(false);

    animation::LeavingClips<LeavingClip> taken = std::exchange(leaving, {});
    taken.add({.player = std::move(last), .progress = {.fade = given}});
    return taken;
}

void AnimatorComponent2D::Playback::startFade(animation::LeavingClips<LeavingClip> taken) noexcept {
    if (player) {
        leaving = std::move(taken);
    }
}

void AnimatorComponent2D::Playback::save(Animator2D::State::Playback& saved) const {
    saved.player = player ? std::optional(player->save()) : std::nullopt;
    const std::vector<LeavingClip>& clips = leaving.getClips();
    saved.leaving.resize(clips.size());
    for (std::size_t index = 0; index < clips.size(); ++index) {
        saved.leaving[index].clip = clips[index].player->getClip().name;
        saved.leaving[index].player = clips[index].player->save();
        saved.leaving[index].progress = clips[index].progress;
    }
}

void AnimatorComponent2D::Playback::restore(const Animator2D::State::Playback& saved, const std::shared_ptr<const Skeleton2D>& skeleton) {
    if (!saved.player) {
        stop();
        return;
    }

    player->restore(*saved.player);
    std::vector<LeavingClip>& clips = leaving.getClips();
    clips.resize(saved.leaving.size());
    for (std::size_t index = 0; index < clips.size(); ++index) {
        LeavingClip& clip = clips[index];
        const Animator2D::State::Playback::Leaving& from = saved.leaving[index];
        if (!clip.player || clip.player->getClip().name != from.clip) {
            clip.player = std::make_unique<ClipPlayer2D>(skeleton, from.clip, ClipPlayer2D::Options{});
        }

        clip.player->restore(from.player);
        clip.progress = from.progress;
    }
}

void AnimatorComponent2D::Playback::mix(core::Fnv1a<std::uint64_t>& hash) const noexcept {
    hash.mix(player ? 1U : 0U);
    if (player) {
        player->save().mix(hash);
    }

    hash.mix(static_cast<std::uint64_t>(leaving.getClips().size()));
    for (const LeavingClip& clip : leaving.getClips()) {
        const std::string& name = clip.player->getClip().name;
        hash.mix(static_cast<std::uint64_t>(name.size()));
        hash.mix(name);
        clip.player->save().mix(hash);
        clip.progress.mix(hash);
    }
}

AnimatorComponent2D::Pool::~Pool() {
    for (const std::unique_ptr<Entry>& entry : entries) {
        entry->leave();
    }
}

void AnimatorComponent2D::Pool::add(const nodes::Node& node) {
    auto entry = std::make_unique<Entry>();
    entry->node = node;
    entry->queue = queue;
    entry->animation = &animation;
    entries.push_back(std::move(entry));
}

void AnimatorComponent2D::Pool::remove(std::size_t index) {
    entries[index]->leave();
    entries[index] = std::move(entries.back());
    entries.pop_back();
}

// The copy shares the skeleton with its tracks, starts from a copy of the pose and from the times of the original, blends as the original does, and listens to nothing and holds no modifiers yet.
void AnimatorComponent2D::Pool::copy(std::size_t index, const nodes::Node& node) {
    const Entry& source = *entries[index];
    auto entry = std::make_unique<Entry>();
    entry->node = node;
    entry->queue = queue;
    entry->animation = &animation;
    entry->clip = source.clip;
    entry->options = source.options;
    entry->holding = source.holding;
    entry->speedTarget = source.speedTarget;
    entry->speedRate = source.speedRate;
    if (source.playback.player) {
        const ClipPlayer2D& played = *source.playback.player;
        entry->options = {.loop = played.getLoop(), .speed = played.getSpeed(), .paused = played.isPaused()};
    }

    entry->skeleton = source.skeleton;
    entry->tracks = source.tracks;
    entry->blendParameter = source.blendParameter;
    if (source.pose) {
        entry->pose = std::make_shared<Pose2D>(*source.pose);

        // The modifiers stay with the original, so the copy starts from the pose that the clips wrote before them.
        if (source.modifiers) {
            source.modifiers->copyClipped(*entry->pose);
        }
    }

    entries.push_back(std::move(entry));
    Entry& made = *entries.back();
    made.start();
    if (made.playback.player && source.playback.player) {
        made.playback.player->restore(source.playback.player->save());
    }
    for (const Layer& layer : source.layers) {
        made.layers.push_back({.name = layer.name, .settings = layer.settings, .mask = layer.mask, .target = layer.target, .rate = layer.rate});
        Layer& copied = made.layers.back();
        made.startLayer(copied);
        if (copied.playback.player && layer.playback.player) {
            copied.playback.player->restore(layer.playback.player->save());
        }
    }

    made.setBlend(source.blend);
}

void AnimatorComponent2D::Pool::gatherQuestions(nodes::Phase, const Batch& batch) {
    for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
        const Entry& entry = *entries[index];
        if (batch.active[index] != 0 && entry.blending && entry.pose && entry.isPlaying()) {
            queue->blends.push_back(entry.blending);
        }
    }
}

void AnimatorComponent2D::Pool::run(nodes::Phase, const Batch& batch) {
    for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
        Entry& entry = *entries[index];
        if (batch.active[index] == 0 && entry.modifiers) {
            entry.modifiers->rest();
        }
        if (batch.active[index] == 0 || !entry.pose) {
            continue;
        }

        // The modifiers also move a pose that no clip plays on.
        if (entry.modifiers && !entry.modifiers->isEmpty()) {
            entry.modifiers->advance(batch.deltaSeconds);
            queue->modified.push_back(entry.modifiers);
        }
        if (!entry.isPlaying()) {
            continue;
        }

        entry.advance(batch.deltaSeconds);
        entry.sample();
    }
}

// A layer that fades moves the pose while its weight changes, even with its clip at rest.
bool AnimatorComponent2D::Pool::isAnimating(std::span<const std::uint8_t> active) const {
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const Entry& entry = *entries[index];
        if (active[index] == 0 || !entry.pose) {
            continue;
        }
        if (entry.playback.player && entry.playback.player->isMoving()) {
            return true;
        }
        if (entry.modifiers && entry.modifiers->isMoving()) {
            return true;
        }
        if (entry.isHeld()) {
            continue;
        }
        if (!entry.playback.leaving.isEmpty() || entry.isChangingSpeed()) {
            return true;
        }
        if (std::ranges::any_of(entry.treeLeaves, [](const std::unique_ptr<TreeLeaf>& leaf) { return leaf->shows && leaf->player->isMoving(); })) {
            return true;
        }

        for (const Layer& layer : entry.layers) {
            if ((layer.playback.player && layer.playback.player->isMoving()) || !layer.playback.leaving.isEmpty() || layer.settings.weight != layer.target) {
                return true;
            }
        }
    }

    return false;
}

ModifierStack2D& AnimatorComponent2D::Entry::takeModifiers() {
    if (!modifiers) {
        modifiers = std::make_shared<ModifierStack2D>(nodes2d::Node2D::from(node), pose);
    }

    return *modifiers;
}

void AnimatorComponent2D::Entry::leave() const noexcept {
    listeners->alive = false;
    if (blending) {
        blending->entry = nullptr;
    }
    if (modifiers) {
        modifiers->follow(nullptr);
    }
}

void AnimatorComponent2D::Entry::setClip(std::string value) {
    if (value != clip) {
        startClip(std::move(value));
    }
}

void AnimatorComponent2D::Entry::startClip(std::string value) {
    clip = std::move(value);
    options.time.reset();
    start();
}

float AnimatorComponent2D::Entry::getTime() const noexcept {
    return playback.player ? playback.player->getTime() : options.time.value_or(0.0F);
}

void AnimatorComponent2D::Entry::setTime(float value) {
    if (playback.player) {
        playback.player->setTime(value);
        return;
    }
    if (!std::isfinite(value) || value < 0.0F) {
        throw std::invalid_argument("The time of an animator is a finite number of seconds from zero, while it was given " + std::to_string(value) + ".");
    }

    options.time = value;
}

float AnimatorComponent2D::Entry::getSpeed() const noexcept {
    return playback.player ? playback.player->getSpeed() : options.speed;
}

void AnimatorComponent2D::Entry::setSpeed(float value) {
    if (playback.player) {
        playback.player->setSpeed(value);
    } else if (!std::isfinite(value)) {
        throw std::invalid_argument("The speed of an animator is a finite number.");
    } else {
        options.speed = value;
    }

    speedTarget = value;
    speedRate = 0.0F;
}

animation::Loop AnimatorComponent2D::Entry::getLoop() const noexcept {
    return playback.player ? playback.player->getLoop() : options.loop;
}

void AnimatorComponent2D::Entry::setLoop(animation::Loop value) noexcept {
    if (playback.player) {
        playback.player->setLoop(value);
        return;
    }

    options.loop = value;
}

bool AnimatorComponent2D::Entry::isPaused() const noexcept {
    return playback.player ? playback.player->isPaused() : options.paused;
}

void AnimatorComponent2D::Entry::setPaused(bool value) noexcept {
    if (playback.player) {
        playback.player->setPaused(value);
        return;
    }

    options.paused = value;
}

bool AnimatorComponent2D::Entry::hasClip(std::string_view name) const noexcept {
    return skeleton && skeleton->findClip(name) != nullptr;
}

// The way the last clip played carries over to the next one, which starts at the time the animator was given or at its start.
void AnimatorComponent2D::Entry::start() {
    if (playback.player) {
        options.loop = playback.player->getLoop();
        options.speed = playback.player->getSpeed();
        options.paused = playback.player->isPaused();
    }

    playback.stop();
    if (!hasClip(clip)) {
        return;
    }

    playback.player = std::make_unique<ClipPlayer2D>(skeleton, clip, options);
    options.time.reset();
}

// The clips that fade out stand still only while the animator is paused, and the way the last one played carries over to the new clip as `start` carries it.
void AnimatorComponent2D::Entry::crossFade(std::string name, const animation::StateGraph::Fade& fade) {
    animation::LeavingClips<LeavingClip> leaving = playback.takeLeaving(fade);
    startClip(std::move(name));
    playback.startFade(std::move(leaving));
}

// The time that the clip starts at, the tracks with their rests and the masks of the layers are checked and the modifiers bind before anything changes, so a skeleton whose clip ends before that time, that keys a track that no plugin added or that lacks a bone that a mask or a modifier names leaves the animator as it was.
void AnimatorComponent2D::Entry::setSkeleton(std::shared_ptr<const Skeleton2D> value) {
    const Clip2D* const named = value ? value->findClip(clip) : nullptr;
    if (named != nullptr && options.time && *options.time > named->duration) {
        throw std::invalid_argument(std::format("The time {} lies outside the clip \"{}\", which lasts {} seconds.", *options.time, clip, named->duration));
    }

    std::vector<animation::AnimationPlugin::Track> found;
    if (value) {
        for (const Skeleton2D::Channel& channel : value->getChannels()) {
            found.push_back(animation->findTrack(channel.track));
        }
    }

    std::optional<std::vector<math::Vec4>> rests = value ? askRests(*value, found) : std::vector<math::Vec4>();
    if (!rests) {
        return;
    }

    std::vector<BoneMask2D> masks;
    for (const Layer& layer : layers) {
        masks.push_back(makeMask(layer.name, layer.settings, value));
    }
    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        if (value) {
            checkTreeMask(*value, leaf->names);
        }
    }

    if (modifiers && value) {
        modifiers->bind(*value);
    }

    // The clips of the trees belong to the skeleton, so the next blend makes them again from the new one.
    treeLeaves.clear();

    tracks = std::make_shared<const std::vector<animation::AnimationPlugin::Track>>(std::move(found));
    skeleton = std::move(value);
    pose = skeleton ? std::make_shared<Pose2D>(skeleton) : nullptr;
    posed.reset();
    if (pose) {
        const std::vector<Skeleton2D::Channel>& channels = skeleton->getChannels();
        for (std::size_t index = 0; index < channels.size(); ++index) {
            pose->setChannelRest(channels[index].track, channels[index].target, (*rests)[index]);
        }

        pose->setRest();
    }
    if (modifiers) {
        modifiers->follow(pose);
    }

    start();
    for (std::size_t index = 0; index < layers.size(); ++index) {
        layers[index].mask = std::move(masks[index]);
        startLayer(layers[index]);
    }
}

void AnimatorComponent2D::Entry::setBlend(std::optional<Animator2D::Blend> value) {
    if (!value) {
        if (blending) {
            blending->entry = nullptr;
        }

        blending.reset();
        blend.reset();
        return;
    }

    const std::string path = node.getPath();
    if (value->layers.empty()) {
        throw std::invalid_argument(std::format("The blend of the animator of \"{}\" needs at least one layer for the blend node \"{}\".", path, value->node));
    }

    for (std::size_t index = 0; index < value->layers.size(); ++index) {
        const std::string& layer = value->layers[index];
        if (findLayer(layer) == nullptr) {
            throw std::invalid_argument(std::format("The blend of the animator of \"{}\" names the layer \"{}\", which the animator lacks. Add the layer first.", path, layer));
        }
        if (std::ranges::count(value->layers, layer) > 1) {
            throw std::invalid_argument(std::format("The blend of the animator of \"{}\" names the layer \"{}\" twice.", path, layer));
        }
    }

    animation::AnimationPlugin::BlendNode found = animation->findBlendNode(value->node);
    auto made = std::make_shared<Blending>();
    made->entry = this;
    made->node = std::move(found);
    made->weights.assign(value->layers.size(), 0.0F);
    made->view = varn::dataview::DataView::wrap(made->weights.data(), made->weights.size() * sizeof(float), {});
    if (blending) {
        blending->entry = nullptr;
    }

    blending = std::move(made);
    blend = std::move(value);
}

void AnimatorComponent2D::Entry::queueTracks() const {
    const std::span<const math::Vec4> channels = pose->getChannels();
    for (std::size_t index = 0; index < tracks->size(); ++index) {
        const animation::AnimationPlugin::Track& track = (*tracks)[index];
        if (track.lifetime.isEnded()) {
            throw std::logic_error(std::format("The animation track \"{}\" left its registry while the animator of \"{}\" still played it. Remove a track once the animators that play it ended.", track.name, node.getPath()));
        }

        queue->trackValues.push_back({.listeners = listeners, .node = node, .skeleton = skeleton, .tracks = tracks, .channel = index, .value = channels[index]});
    }
}

// A plugin may run code of the app while it tells a rest, so the rests wait in a list of the call. Every skeleton brings a pose of its own, so another pose tells that the animator took another skeleton meanwhile.
std::optional<std::vector<math::Vec4>> AnimatorComponent2D::Entry::askRests(const Skeleton2D& asked, const std::vector<animation::AnimationPlugin::Track>& channelTracks) const {
    const std::shared_ptr<Listeners> held = listeners;
    const std::shared_ptr<Pose2D> asking = pose;
    std::vector<math::Vec4> rests;
    for (std::size_t index = 0; index < channelTracks.size(); ++index) {
        // A track that left while another one answered keeps no rest, and the next update names it.
        const animation::AnimationPlugin::Track& track = channelTracks[index];
        if (track.lifetime.isEnded()) {
            rests.push_back({});
            continue;
        }

        rests.push_back(track.client.getRest(node.getTree().getKey(), node.getKey(), asked.getChannels()[index].target));
        if (!held->alive || pose != asking) {
            return std::nullopt;
        }
    }

    return rests;
}

void AnimatorComponent2D::Entry::addLayer(std::string_view name, const Animator2D::Layer& settings) {
    const std::string path = node.getPath();
    if (name.empty()) {
        throw std::invalid_argument("A layer of the animator of \"" + path + "\" needs a name, which the animator finds it by.");
    }
    if (findLayer(name) != nullptr) {
        throw std::invalid_argument(std::format("The animator of \"{}\" holds a layer named \"{}\" already.", path, name));
    }
    if (!(settings.weight >= 0.0F && settings.weight <= 1.0F)) {
        throw std::invalid_argument(std::format("The weight of the layer \"{}\" must be from 0 to 1, while it was given {}.", name, settings.weight));
    }
    if (!std::isfinite(settings.speed)) {
        throw std::invalid_argument(std::format("The speed of the layer \"{}\" must be a finite number.", name));
    }
    if (!skeleton) {
        throw std::invalid_argument(std::format("The animator of \"{}\" has no skeleton, so it has no clip \"{}\" for the layer \"{}\". Give it a skeleton first.", path, settings.clip, name));
    }
    if (!hasClip(settings.clip)) {
        throw std::invalid_argument(std::format("The skeleton of the animator of \"{}\" holds no clip named \"{}\" for the layer \"{}\".", path, settings.clip, name));
    }

    BoneMask2D mask = makeMask(name, settings, skeleton);
    posed.reset();
    layers.push_back({.name = std::string(name), .settings = settings, .mask = std::move(mask), .target = settings.weight, .rate = 0.0F});
    startLayer(layers.back());
}

BoneMask2D AnimatorComponent2D::Entry::makeMask(std::string_view layer, const Animator2D::Layer& settings, const std::shared_ptr<const Skeleton2D>& masked) const {
    if (settings.mask.empty() || !masked) {
        return {};
    }

    try {
        return {masked, settings.mask};
    } catch (const std::invalid_argument& error) {
        throw std::invalid_argument(std::format("The layer \"{}\" of the animator of \"{}\" has a mask that cannot apply. {}", layer, node.getPath(), error.what()));
    }
}

void AnimatorComponent2D::Entry::startLayer(Layer& layer) {
    layer.playback.stop();
    if (!hasClip(layer.settings.clip)) {
        return;
    }

    layer.playback.player = std::make_unique<ClipPlayer2D>(skeleton, layer.settings.clip, ClipPlayer2D::Options{.loop = layer.settings.loop, .speed = layer.settings.speed});
}

void AnimatorComponent2D::Entry::crossFadeLayer(Layer& layer, std::string name, const animation::StateGraph::Fade& fade) {
    animation::LeavingClips<LeavingClip> leaving = layer.playback.takeLeaving(fade);
    layer.settings.clip = std::move(name);
    startLayer(layer);
    layer.playback.startFade(std::move(leaving));
}

AnimatorComponent2D::Layer* AnimatorComponent2D::Entry::findLayer(std::string_view name) noexcept {
    const auto found = std::ranges::find(layers, name, &Layer::name);
    return found != layers.end() ? &*found : nullptr;
}

AnimatorComponent2D::Layer& AnimatorComponent2D::Entry::getLayer(std::string_view name) {
    Layer* layer = findLayer(name);
    if (layer == nullptr) {
        throw std::invalid_argument(std::format("The animator of \"{}\" holds no layer named \"{}\".", node.getPath(), name));
    }

    return *layer;
}

bool AnimatorComponent2D::Entry::isPlaying() const noexcept {
    return playback.player || showsTree() || std::ranges::any_of(layers, [](const Layer& layer) { return layer.playback.player != nullptr; });
}

bool AnimatorComponent2D::Entry::isHeld() const noexcept {
    return playback.player ? playback.player->isPaused() : options.paused;
}

bool AnimatorComponent2D::Entry::isChangingSpeed() const noexcept {
    return playback.player && speedRate != 0.0F && playback.player->getSpeed() != speedTarget;
}

void AnimatorComponent2D::Entry::advanceSpeed(float step) {
    if (!isChangingSpeed()) {
        return;
    }

    const float speed = playback.player->getSpeed();
    const float change = speedRate * step;
    playback.player->setSpeed(speed < speedTarget ? std::min(speedTarget, speed + change) : std::max(speedTarget, speed - change));
}

void AnimatorComponent2D::Entry::advance(float deltaSeconds) {
    const float step = isHeld() ? 0.0F : deltaSeconds;
    advanceSpeed(step);
    advancePlayback(playback, step, nullptr, true);
    advanceTree(step);
    for (Layer& layer : layers) {
        float& weight = layer.settings.weight;
        if (weight < layer.target) {
            weight = std::min(layer.target, weight + layer.rate * step);
        } else if (weight > layer.target) {
            weight = std::max(layer.target, weight - layer.rate * step);
        }

        advancePlayback(layer.playback, step, layer.settings.sync ? playback.player.get() : nullptr, weight > 0.0F);
    }
}

// The events point into the clips of the skeleton, which each pending event keeps alive until its delivery. A clip that follows another moves only in an update that moves the time, so a held animator holds both. The events of a layer that shows nothing of its clip are left out, while the end of the clip still counts.
void AnimatorComponent2D::Entry::advancePlayback(Playback& played, float step, const ClipPlayer2D* leader, bool shows) {
    if (!played.player) {
        return;
    }

    const bool completes = leader != nullptr && step > 0.0F ? played.player->advanceToShare(leader->getShare()) : played.player->advance(step);
    queuePassed(*played.player, shows, completes);

    // Each clip that fades out moves after the clip that follows it, whose share of a pass a fade that syncs gives it.
    const ClipPlayer2D* next = played.player.get();
    for (LeavingClip& leaver : std::views::reverse(played.leaving.getClips())) {
        if (leaver.progress.fade.sync && step > 0.0F) {
            static_cast<void>(leaver.player->advanceToShare(next->getShare()));
        } else {
            static_cast<void>(leaver.player->advance(step));
        }

        next = leaver.player.get();
    }

    played.leaving.removeOldest(played.leaving.advance(step));
}

void AnimatorComponent2D::Entry::queuePassed(const ClipPlayer2D& played, bool shows, bool completes) {
    const Clip2D& playing = played.getClip();
    for (const std::size_t event : shows ? played.getPassed() : std::span<const std::size_t>{}) {
        queue->pending.push_back({.listeners = listeners, .skeleton = skeleton, .clip = &playing, .event = &playing.events[event]});
    }
    if (completes) {
        queue->pending.push_back({.listeners = listeners, .skeleton = skeleton, .clip = &playing, .time = played.getTime()});
    }
}

void AnimatorComponent2D::Entry::blendLeaves(std::span<const animation::BlendTree::Leaf> leaves, float weight) {
    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        leaf->showed = leaf->shows;
        leaf->shows = false;
        leaf->leader = nullptr;
    }

    for (const animation::BlendTree::Leaf& given : leaves) {
        TreeLeaf& leaf = takeTreeLeaf(given.key, given.clip, given.mask);
        ClipPlayer2D& played = *leaf.player;
        leaf.shows = true;
        leaf.weight = given.weight;
        leaf.additive = given.additive;
        leaf.group = given.group;
        if (played.getSpeed() != given.speed) {
            played.setSpeed(given.speed);
        }
        if (played.getLoop() != given.loop) {
            played.setLoop(given.loop);
        }
        if (given.seek) {
            played.setTime(*given.seek);
        } else if (!leaf.showed) {
            played.setTime(animation::Playhead::getStart(played.getClip().duration, given.speed));
        }
    }

    linkLeaders();
    treeWeight = weight;
    if (weight >= 1.0F && playback.player) {
        setClip({});
    }
}

bool AnimatorComponent2D::Entry::showsTree() const noexcept {
    return std::ranges::any_of(treeLeaves, [](const std::unique_ptr<TreeLeaf>& leaf) { return leaf->shows; });
}

// Another graph, or the same one read again, may play another clip under the key.
AnimatorComponent2D::TreeLeaf& AnimatorComponent2D::Entry::takeTreeLeaf(std::uint64_t key, std::string_view name, const animation::BlendTree::Mask* mask) {
    const auto found = std::ranges::find(treeLeaves, key, [](const std::unique_ptr<TreeLeaf>& leaf) { return leaf->key; });
    if (found == treeLeaves.end()) {
        return addTreeLeaf(key, name, mask);
    }

    TreeLeaf& leaf = **found;
    const bool sameMask = mask != nullptr ? leaf.names == *mask : leaf.names.empty();
    if (sameMask && leaf.player->getClip().name == name) {
        return leaf;
    }

    treeLeaves.erase(found);
    return addTreeLeaf(key, name, mask);
}

AnimatorComponent2D::TreeLeaf& AnimatorComponent2D::Entry::addTreeLeaf(std::uint64_t key, std::string_view name, const animation::BlendTree::Mask* names) {
    if (!hasClip(name)) {
        throw std::invalid_argument(std::format("The animator of \"{}\" has no clip \"{}\" in its skeleton, which its blend tree plays. Give the animator a skeleton that holds the clip.", node.getPath(), name));
    }

    auto leaf = std::make_unique<TreeLeaf>();
    posed.reset();
    leaf->key = key;
    if (names != nullptr) {
        checkTreeMask(*skeleton, *names);
        leaf->names = *names;
        leaf->mask = BoneMask2D(skeleton, *names);
    }
    leaf->player = std::make_unique<ClipPlayer2D>(skeleton, name, ClipPlayer2D::Options{});
    treeLeaves.push_back(std::move(leaf));
    return *treeLeaves.back();
}

// The heaviest clip of a group leads it, the first of the clips of one weight among them.
void AnimatorComponent2D::Entry::linkLeaders() {
    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        leaf->leader = nullptr;
        if (!leaf->shows || !leaf->group) {
            continue;
        }

        const TreeLeaf* heaviest = nullptr;
        for (const std::unique_ptr<TreeLeaf>& other : treeLeaves) {
            if (other->shows && other->group == leaf->group && (heaviest == nullptr || other->weight > heaviest->weight)) {
                heaviest = other.get();
            }
        }

        leaf->leader = heaviest == leaf.get() ? nullptr : heaviest;
    }

    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        leaf->reports = leaf->shows && leaf->leader == nullptr;
    }
}

void AnimatorComponent2D::Entry::checkTreeMask(const Skeleton2D& checked, const animation::BlendTree::Mask& names) const {
    for (const auto& [bone, weight] : names) {
        if (!checked.findBone(bone)) {
            throw std::invalid_argument(std::format("The skeleton of the animator of \"{}\" has no bone \"{}\", which a mask of its blend tree names.", node.getPath(), bone));
        }
    }
}

// The clips that lead or keep no step move first, so the clips that follow them take the share of the pass of this update.
void AnimatorComponent2D::Entry::advanceTree(float step) {
    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        if (leaf->shows && leaf->leader == nullptr) {
            const bool completes = leaf->player->advance(step);
            queuePassed(*leaf->player, true, completes);
        }
    }

    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        if (leaf->shows && leaf->leader != nullptr && step > 0.0F) {
            static_cast<void>(leaf->player->advanceToShare(leaf->leader->player->getShare()));
        }
    }
}

// The clip under the trees keeps the share that the trees leave it, so the first clip of a tree that covers a part takes all of it from the clips before it, and each clip after it takes its weight over the weights summed so far, while the clips that add go over them by their weights alone.
void AnimatorComponent2D::Entry::sampleTree() {
    if (treeWeight <= 0.0F || !showsTree()) {
        return;
    }

    const std::size_t boneCount = skeleton->getBones().size();
    treeTotals.assign(boneCount + 1, 1.0F - treeWeight);
    treeShares.resize(boneCount);
    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        if (!leaf->shows || leaf->additive || leaf->weight <= 0.0F) {
            continue;
        }

        for (std::size_t bone = 0; bone < boneCount; ++bone) {
            const float part = leaf->weight * leaf->mask.getBoneShare(bone);
            treeTotals[bone] += part;
            treeShares[bone] = treeTotals[bone] > 0.0F ? part / treeTotals[bone] : 0.0F;
        }

        const float channelPart = leaf->weight * (leaf->mask.isEmpty() ? 1.0F : 0.0F);
        float& channelTotal = treeTotals[boneCount];
        channelTotal += channelPart;
        const float channelShare = channelTotal > 0.0F ? channelPart / channelTotal : 0.0F;
        leaf->shares.setShares(skeleton, treeShares, channelShare);
        leaf->player->sample(*pose, 1.0F, leaf->shares);
    }

    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        if (leaf->shows && leaf->additive && leaf->weight > 0.0F) {
            leaf->player->sampleAdditive(*pose, leaf->weight, leaf->mask);
        }
    }
}

std::uint64_t AnimatorComponent2D::Entry::computePoseSource() const noexcept {
    core::Fnv1a<std::uint64_t> hash;
    // clang-format off
    const auto mixNumber = [&hash](float value) { hash.mix(std::bit_cast<std::uint32_t>(value)); };
    const auto mixPlayer = [&hash, &mixNumber](const ClipPlayer2D* played, float weight) {
        hash.mix(played != nullptr ? 1U : 0U);
        if (played != nullptr) {
            hash.mix(played->getClip().name);
            mixNumber(played->getTime());
            hash.mix(played->isFinished() ? 1U : 0U);
        }

        mixNumber(weight);
    };
    const auto mixPlayback = [&mixPlayer](const Playback& played) {
        mixPlayer(played.player.get(), played.leaving.getPlayingWeight());
        played.leaving.visit([&mixPlayer](const LeavingClip& leaver, animation::LeavingClips<LeavingClip>::Part part) { mixPlayer(leaver.player.get(), part.weight); });
    };
    // clang-format on
    for (const float value : {pose->position.x, pose->position.y, pose->rotation, pose->scale.x, pose->scale.y, treeWeight}) {
        mixNumber(value);
    }

    hash.mix(holding ? 1U : 0U);
    mixPlayback(playback);
    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        hash.mix(leaf->shows ? 1U : 0U);
        hash.mix(leaf->additive ? 1U : 0U);
        mixPlayer(leaf->player.get(), leaf->weight);
    }

    for (const Layer& layer : layers) {
        hash.mix(static_cast<std::uint64_t>(layer.settings.mode));
        hash.mix(layer.settings.holding ? 1U : 0U);
        mixNumber(layer.settings.weight);
        mixPlayback(layer.playback);
    }

    return hash.getValue();
}

void AnimatorComponent2D::Entry::sample() {
    const Posed next{.source = computePoseSource(), .revision = pose->getRevision()};
    if (!modifiers && posed == next) {
        queueTracks();
        return;
    }

    pose->setRest();
    samplePlayback(playback, 1.0F, {}, holding, animation::LayerMode::Override);
    sampleTree();
    for (const Layer& layer : layers) {
        if (layer.settings.weight > 0.0F) {
            samplePlayback(layer.playback, layer.settings.weight, layer.mask, layer.settings.holding, layer.settings.mode);
        }
    }

    pose->computeWorldTransforms();
    posed = Posed{.source = next.source, .revision = pose->getRevision()};
    if (modifiers) {
        modifiers->markWritten();
    }
    queueTracks();
}

// A clip that crossfades samples it and the clips that fade out over the pose before them, and the pose becomes their blend, each clip over the ones before it by the share of its fade, mixed in by the weight and the mask of the layer. The clips of an additive layer add to the pose instead, each by its part of the blend.
void AnimatorComponent2D::Entry::samplePlayback(const Playback& played, float weight, const BoneMask2D& mask, bool holds, animation::LayerMode mode) {
    if (!played.player || (!holds && played.player->isFinished())) {
        return;
    }

    if (mode == animation::LayerMode::Additive) {
        played.player->sampleAdditive(*pose, weight * played.leaving.getPlayingWeight(), mask);
        // clang-format off
        played.leaving.visit([&](const LeavingClip& leaver, animation::LeavingClips<LeavingClip>::Part part) {
            leaver.player->sampleAdditive(*pose, weight * part.weight, mask);
        });
        // clang-format on
        return;
    }

    if (played.leaving.isEmpty()) {
        played.player->sample(*pose, weight, mask);
        return;
    }

    pose->save(before);
    const std::vector<LeavingClip>& clips = played.leaving.getClips();
    for (std::size_t index = 0; index < clips.size(); ++index) {
        pose->restore(before);
        clips[index].player->sample(*pose, 1.0F);
        if (index > 0) {
            pose->blend(before, faded, played.leaving.getMix(index - 1), 1.0F);
        }

        pose->save(faded);
    }

    pose->restore(before);
    played.player->sample(*pose, 1.0F);
    pose->blend(before, faded, played.leaving.getPlayingWeight(), weight, mask);
}

void AnimatorComponent2D::Entry::save(Animator2D::State& state) const {
    state.clip = clip;
    state.options = options;
    state.holding = holding;
    state.speedTarget = speedTarget;
    state.speedRate = speedRate;
    state.blendParameter = blendParameter;
    playback.save(state.playback);
    state.layers.resize(layers.size());
    for (std::size_t index = 0; index < layers.size(); ++index) {
        const Layer& layer = layers[index];
        Animator2D::State::Layer& saved = state.layers[index];
        saved.name = layer.name;
        saved.clip = layer.settings.clip;
        saved.weight = layer.settings.weight;
        saved.target = layer.target;
        saved.rate = layer.rate;
        layer.playback.save(saved.playback);
    }

    state.leaves.clear();
    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        state.leaves.push_back({.key = leaf->key, .clip = leaf->player->getClip().name, .mask = leaf->names, .weight = leaf->weight, .additive = leaf->additive, .shows = leaf->shows, .group = leaf->group, .player = leaf->player->save()});
    }
    state.treeWeight = treeWeight;
    if (modifiers) {
        modifiers->save(state);
    } else {
        state.modifiers.clear();
        state.rested = false;
    }
}

// The layers are what the app set up, so a restore takes back their clips, weights and players and never adds or removes one. A clip that plays in the state starts again only when another one plays, so a restore of the same clips allocates nothing.
void AnimatorComponent2D::Entry::restore(const Animator2D::State& state) {
    const bool sameLayers = std::ranges::equal(layers, state.layers, [](const Layer& layer, const Animator2D::State::Layer& saved) { return layer.name == saved.name; });
    if (!sameLayers) {
        throw std::invalid_argument("The animator of \"" + node.getPath() + "\" holds other layers than the state it restores. Restore a state into an animator with the same layers, added in the same order.");
    }

    const bool sameModifiers = modifiers ? modifiers->holds(state.modifiers) : state.modifiers.empty();
    if (!sameModifiers) {
        throw std::invalid_argument("The animator of \"" + node.getPath() + "\" holds other skeleton modifiers than the state it restores. Restore a state into an animator with the same modifiers, added in the same order.");
    }

    requireSavedClips(state.clip, state.playback);
    for (const Animator2D::State::Layer& saved : state.layers) {
        requireSavedClips(saved.clip, saved.playback);
    }
    for (const Animator2D::State::Leaf& saved : state.leaves) {
        if (!hasClip(saved.clip)) {
            throw std::invalid_argument(std::format("The animator of \"{}\" has no clip \"{}\" in its skeleton, which plays in the state it restores. Give the animator the skeleton that played the state first.", node.getPath(), saved.clip));
        }
        checkTreeMask(*skeleton, saved.mask);
    }

    const bool playsAnother = !playback.player || playback.player->getClip().name != state.clip;
    if (clip != state.clip || (state.playback.player && playsAnother)) {
        clip = state.clip;
        start();
    }
    options = state.options;
    holding = state.holding;
    speedTarget = state.speedTarget;
    speedRate = state.speedRate;
    blendParameter = state.blendParameter;
    playback.restore(state.playback, skeleton);

    for (std::size_t index = 0; index < layers.size(); ++index) {
        Layer& layer = layers[index];
        const Animator2D::State::Layer& saved = state.layers[index];
        layer.settings.weight = saved.weight;
        layer.target = saved.target;
        layer.rate = saved.rate;
        const bool layerPlaysAnother = !layer.playback.player || layer.playback.player->getClip().name != saved.clip;
        if (layer.settings.clip != saved.clip || (saved.playback.player && layerPlaysAnother)) {
            layer.settings.clip = saved.clip;
            startLayer(layer);
        }
        layer.playback.restore(saved.playback, skeleton);
    }
    restoreTree(state);
    if (modifiers) {
        modifiers->restore(state);
    }

    if (pose) {
        sample();
    }
}

// A clip of a tree that the animator holds under the same key goes on with its player, so a restore of the same blend allocates nothing. The clips take the order of the state, since the order in which the weights add up shows in the last bits of the pose, and the clips that came after the state leave.
void AnimatorComponent2D::Entry::restoreTree(const Animator2D::State& state) {
    for (std::size_t index = 0; index < state.leaves.size(); ++index) {
        const Animator2D::State::Leaf& saved = state.leaves[index];
        TreeLeaf& leaf = takeTreeLeaf(saved.key, saved.clip, saved.mask.empty() ? nullptr : &saved.mask);
        leaf.weight = saved.weight;
        leaf.additive = saved.additive;
        leaf.shows = saved.shows;
        leaf.showed = saved.shows;
        leaf.group = saved.group;
        leaf.player->restore(saved.player);
        std::swap(treeLeaves[index], *std::ranges::find(treeLeaves, saved.key, [](const std::unique_ptr<TreeLeaf>& held) { return held->key; }));
    }

    treeLeaves.resize(state.leaves.size());
    linkLeaders();
    treeWeight = state.treeWeight;
}

void AnimatorComponent2D::Entry::requireSavedClips(const std::string& played, const Animator2D::State::Playback& saved) const {
    const auto leaving = std::ranges::find_if(saved.leaving, [this](const Animator2D::State::Playback::Leaving& leaver) { return !hasClip(leaver.clip); });
    const bool playedMissing = saved.player && !hasClip(played);
    if (!playedMissing && leaving == saved.leaving.end()) {
        return;
    }

    const std::string& missing = playedMissing ? played : leaving->clip;
    throw std::invalid_argument(std::format("The animator of \"{}\" has no clip \"{}\" in its skeleton, which plays in the state it restores. Give the animator the skeleton that played the state first.", node.getPath(), missing));
}

std::uint64_t AnimatorComponent2D::Entry::computeStateHash() const noexcept {
    core::Fnv1a<std::uint64_t> hash;
    hash.mix(static_cast<std::uint64_t>(clip.size()));
    hash.mix(clip);
    hash.mix(std::bit_cast<std::uint32_t>(options.speed));
    hash.mix(static_cast<std::uint64_t>(options.loop));
    hash.mix(options.paused ? 1U : 0U);
    hash.mix(options.time ? 1U : 0U);
    hash.mix(std::bit_cast<std::uint32_t>(options.time.value_or(0.0F)));
    hash.mix(holding ? 1U : 0U);
    hash.mix(std::bit_cast<std::uint32_t>(speedTarget));
    hash.mix(std::bit_cast<std::uint32_t>(speedRate));
    hash.mix(std::bit_cast<std::uint32_t>(blendParameter.x));
    hash.mix(std::bit_cast<std::uint32_t>(blendParameter.y));
    playback.mix(hash);
    for (const std::unique_ptr<TreeLeaf>& leaf : treeLeaves) {
        hash.mix(leaf->key);
        hash.mix(std::bit_cast<std::uint32_t>(leaf->weight));
        hash.mix(leaf->additive ? 1U : 0U);
        hash.mix(leaf->shows ? 1U : 0U);
        hash.mix(static_cast<std::uint64_t>(leaf->group.value_or(std::numeric_limits<std::size_t>::max())));
        leaf->player->save().mix(hash);
    }
    hash.mix(std::bit_cast<std::uint32_t>(treeWeight));
    for (const Layer& layer : layers) {
        hash.mix(static_cast<std::uint64_t>(layer.settings.clip.size()));
        hash.mix(layer.settings.clip);
        hash.mix(std::bit_cast<std::uint32_t>(layer.settings.weight));
        hash.mix(std::bit_cast<std::uint32_t>(layer.target));
        hash.mix(std::bit_cast<std::uint32_t>(layer.rate));
        hash.mix(static_cast<std::uint64_t>(layer.settings.mode));
        hash.mix(layer.settings.sync ? 1U : 0U);
        hash.mix(layer.settings.holding ? 1U : 0U);
        layer.playback.mix(hash);
    }
    if (modifiers) {
        modifiers->mix(hash);
    }

    return hash.getValue();
}

} // namespace haylen::animation2d
