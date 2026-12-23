#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "gpu/HandleTable.hpp"
#include "gpu/PipelineRules.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The bundles of a device that runs a bundle as the calls it recorded: the bundle that records takes each pipeline, bindings and draw after its rules passed, and running it makes the same calls of the device again in the pass, through the rules and the commands of the pass. A device whose graphics API records bundles of its own keeps their calls here too, to check them in every pass that runs them.
class RecordedBundles final {
  public:
    // A draw with the counts of `Device::draw`.
    struct Draw {
        int first = 0;
        int count = 0;
        int instances = 0;
    };

    using Command = std::variant<Device::Pipeline, Device::Bindings, Draw, Device::IndirectDraws>;

    // A bundle that finished recording, with the attachments of the passes it runs in.
    struct Bundle {
        PipelineRules::Targets targets{};
        std::vector<Command> commands;
        std::string label;
    };

    void begin(std::string_view label);

    // Keeps the command in the bundle that records, and answers whether one records, so the device records nothing into a pass.
    bool record(const Command& command);

    // Ends the bundle that records and keeps it under the handle it returns.
    [[nodiscard]] Device::Bundle end(const PipelineRules::Targets& targets);

    // The bundle of the handle, which throws `ContractError` of the rule `MissingObject` when the handle names no live bundle.
    [[nodiscard]] const Bundle& get(Device::Bundle bundle) const;

    void destroy(Device::Bundle bundle) noexcept;

    [[nodiscard]] int size() const noexcept {
        return bundles.size();
    }

    void continueAfter(std::uint32_t losses, std::size_t taken) noexcept {
        bundles.continueAfter(losses, taken);
    }

    [[nodiscard]] std::size_t getLastSlot() const noexcept {
        return bundles.getLastSlot();
    }

    // Makes the calls of the bundle on the device, as the pass that runs it would make them.
    static void replay(Device& device, const Bundle& bundle);

  private:
    // The calls of the device that replay each command.
    struct Replay {
        Device& device;

        void operator()(Device::Pipeline pipeline) const;
        void operator()(const Device::Bindings& bindings) const;
        void operator()(const Draw& draw) const;
        void operator()(const Device::IndirectDraws& indirect) const;
    };

    HandleTable<Bundle> bundles{"bundle"};
    std::vector<Command> recording;
    std::string recordingLabel;
    bool recordingOpen = false;
};

} // namespace haylen::gpu
