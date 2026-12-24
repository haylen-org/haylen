#include "3d/animation/Timelines3DService.hpp"

#include <memory>
#include <utility>

#include "haylen/core/ContractError.hpp"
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
