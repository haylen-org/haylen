#include "3d/animation/Clips3DService.hpp"

#include <memory>
#include <string>
#include <utility>

#include "core/VariantJson.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::animation3d {

void Clips3DService::start(core::Engine& owner) noexcept {
    clips.start(owner);
}

void Clips3DService::stop() {
    clips.stop();
}

HaylenHandle Clips3DService::create(HaylenOwner owner, const Clips3DClient::Options& options) {
    // clang-format off
    std::shared_ptr<Clip3D> made = core::ContractError::asInvalidResult([&] {
        Clip3D::Description description{.name = std::string(options.name)};
        for (const HaylenAnimation3DClips3DTrack& track : options.tracks) {
            description.tracks.push_back(toTrack(Clips3DClient::Track::fromC(track)));
        }

        for (const HaylenAnimation3DClips3DEvent& given : options.events) {
            const auto event = Clips3DClient::Event::fromC(given);
            description.events.push_back({.time = event.time, .name = std::string(event.name), .data = core::VariantJson::toJson(event.data)});
        }

        if (options.duration != 0.0F) {
            description.duration = options.duration;
        }

        return std::make_shared<Clip3D>(std::move(description));
    });
    // clang-format on
    return clips.add(std::move(made), owner);
}

HaylenInstance Clips3DService::getInstance(HaylenHandle clip) {
    return clips.getInstance(clip);
}

HaylenHandle Clips3DService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    return clips.fromInstance(instance, owner);
}

void Clips3DService::release(HaylenHandle clip) {
    clips.release(clip);
}

Track3D Clips3DService::toTrack(const Clips3DClient::Track& given) {
    Track3D::Description track{
        .target = std::string(given.target),
        .property = std::string(given.property),
        .type = core::ContractEnums::convert<Track3D::Type>(given.type, "type of a track"),
        .interpolation = core::ContractEnums::check(given.interpolation, "interpolation of a track"),
        .times = {given.times.begin(), given.times.end()},
        .values = {given.values.begin(), given.values.end()},
        .handles = {given.handles.begin(), given.handles.end()},
    };
    for (const HaylenString text : given.strings) {
        track.strings.emplace_back(core::ContractValues::fromC(text));
    }

    if (given.limits) {
        track.min = given.min;
        track.max = given.max;
    }

    return Track3D(std::move(track));
}

} // namespace haylen::animation3d
