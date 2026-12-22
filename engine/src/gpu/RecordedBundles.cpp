#include "gpu/RecordedBundles.hpp"

#include <utility>

namespace haylen::gpu {

void RecordedBundles::begin(std::string_view label) {
    recording.clear();
    recordingLabel.assign(label);
    recordingOpen = true;
}

bool RecordedBundles::record(const Command& command) {
    if (!recordingOpen) {
        return false;
    }

    recording.push_back(command);
    return true;
}

Device::Bundle RecordedBundles::end(const PipelineRules::Targets& targets) {
    recordingOpen = false;
    Bundle bundle{.targets = targets, .commands = std::exchange(recording, {}), .label = std::exchange(recordingLabel, {})};
    return {bundles.add(std::move(bundle))};
}

const RecordedBundles::Bundle& RecordedBundles::get(Device::Bundle bundle) const {
    return bundles.get(bundle.id);
}

void RecordedBundles::destroy(Device::Bundle bundle) noexcept {
    bundles.remove(bundle.id);
}

void RecordedBundles::replay(Device& device, const Bundle& bundle) {
    const Replay calls{.device = device};
    for (const Command& command : bundle.commands) {
        std::visit(calls, command);
    }
}

void RecordedBundles::Replay::operator()(Device::Pipeline pipeline) const {
    device.applyPipeline(pipeline);
}

void RecordedBundles::Replay::operator()(const Device::Bindings& bindings) const {
    device.applyBindings(bindings);
}

void RecordedBundles::Replay::operator()(const Draw& draw) const {
    device.draw(draw.first, draw.count, draw.instances);
}

void RecordedBundles::Replay::operator()(const Device::IndirectDraws& indirect) const {
    device.drawIndirect(indirect);
}

} // namespace haylen::gpu
