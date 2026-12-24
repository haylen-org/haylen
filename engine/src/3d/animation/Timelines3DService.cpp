#include "3d/animation/Timelines3DService.hpp"

#include <cstddef>
#include <format>
#include <memory>
#include <string>
#include <utility>

#include "haylen/animation/Event.hpp"
#include "haylen/contract/c/HaylenAnimation3D.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::animation3d {

void Timelines3DService::start(core::Engine& owner) noexcept {
    timelines.start(owner);
}

void Timelines3DService::stop() {
    timelines.stop();
}

Timeline3D Timelines3DService::read(const Timelines3DClient::Options& options, const char* function) {
    // clang-format off
    return core::ContractError::asInvalidResult([&] {
        const core::Json document = core::JsonReader::parse(options.document, function);
        return Timeline3D::read(core::JsonReader(document, function));
    });
    // clang-format on
}

HaylenHandle Timelines3DService::create(HaylenOwner owner, const Timelines3DClient::Options& options) {
    return timelines.add(std::make_shared<Timeline3D>(read(options, "Timelines3D.create")), owner);
}

void Timelines3DService::replace(HaylenHandle timeline, const Timelines3DClient::Options& options) {
    const std::shared_ptr<Timeline3D> replaced = timelines.get(timeline);
    Timeline3D fresh = read(options, "Timelines3D.replace");
    core::ContractError::asInvalidResult([&] { replaced->replace(std::move(fresh)); });
}

Timelines3DClient::Info Timelines3DService::getInfo(HaylenHandle timeline) {
    const std::shared_ptr<const Timeline3D> found = timelines.get(timeline);
    return {.name = found->getName(), .duration = found->getDuration()};
}

std::string_view Timelines3DService::name(math::Easing::Type ease) {
    return core::EnumNames<math::Easing::Type>::name(ease);
}

void Timelines3DService::getClips(HaylenHandle timeline, HaylenSink clips) {
    const std::shared_ptr<const Timeline3D> found = timelines.get(timeline);
    for (const Timeline3D::ClipTrack& track : found->getClips()) {
        for (const Timeline3D::ClipSegment& segment : track.segments) {
            const HaylenAnimation3DTimelines3DClip written = Timelines3DClient::Clip::toC({
                .node = track.node,
                .start = segment.start,
                .duration = segment.duration,
                .clip = segment.clip,
                .offset = segment.offset,
                .speed = segment.speed,
                .ease = name(segment.ease),
            });
            clips.write(clips.user, &written);
        }
    }
}

void Timelines3DService::getCameras(HaylenHandle timeline, HaylenSink cameras) {
    const std::shared_ptr<const Timeline3D> found = timelines.get(timeline);
    for (const Timeline3D::CameraCut& cut : found->getCameras()) {
        const HaylenAnimation3DTimelines3DCamera written = Timelines3DClient::Camera::toC({.time = cut.time, .node = cut.node});
        cameras.write(cameras.user, &written);
    }
}

void Timelines3DService::getSounds(HaylenHandle timeline, HaylenSink sounds) {
    const std::shared_ptr<const Timeline3D> found = timelines.get(timeline);
    for (const Timeline3D::SoundSegment& segment : found->getSounds()) {
        const HaylenAnimation3DTimelines3DSound written = Timelines3DClient::Sound::toC({.node = segment.node, .start = segment.start, .duration = segment.duration, .sound = segment.sound, .offset = segment.offset});
        sounds.write(sounds.user, &written);
    }
}

void Timelines3DService::getEvents(HaylenHandle timeline, HaylenSink events) {
    const std::shared_ptr<const Timeline3D> found = timelines.get(timeline);
    for (const animation::Event& event : found->getEvents()) {
        const std::string data = event.data.dump();
        const HaylenAnimation3DTimelines3DEvent written = Timelines3DClient::Event::toC({.time = event.time, .name = event.name, .data = data});
        events.write(events.user, &written);
    }
}

void Timelines3DService::getProperties(HaylenHandle timeline, HaylenSink properties) {
    const std::shared_ptr<const Timeline3D> found = timelines.get(timeline);
    for (const Timeline3D::PropertyTrack& track : found->getProperties()) {
        const std::string_view property = track.target == Timeline3D::Target::Component ? std::string_view(track.property) : core::EnumNames<Timeline3D::Target>::name(track.target);
        const HaylenAnimation3DTimelines3DProperty written = Timelines3DClient::Property::toC({.node = track.node, .component = track.component, .property = property});
        properties.write(properties.user, &written);
    }
}

void Timelines3DService::getKeys(HaylenHandle timeline, std::uint32_t property, HaylenSink keys) {
    const std::shared_ptr<const Timeline3D> found = timelines.get(timeline);
    const std::size_t count = found->getProperties().size();
    if (property >= count) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The timeline has no property {}. It moves {} properties, which count from 0.", property, count));
    }

    for (const Timeline3D::Key& key : found->getProperties()[property].keys) {
        const std::string value = key.value.dump();
        const HaylenAnimation3DTimelines3DKey written = Timelines3DClient::Key::toC({.time = key.time, .value = value, .interpolation = key.interpolation, .ease = name(key.ease)});
        keys.write(keys.user, &written);
    }
}

HaylenInstance Timelines3DService::getInstance(HaylenHandle timeline) {
    return timelines.getInstance(timeline);
}

HaylenHandle Timelines3DService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    return timelines.fromInstance(instance, owner);
}

void Timelines3DService::release(HaylenHandle timeline) {
    timelines.release(timeline);
}

} // namespace haylen::animation3d
