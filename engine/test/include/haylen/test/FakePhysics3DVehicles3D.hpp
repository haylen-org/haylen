// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `b8f8022f25d41c3335fc3a6e48a7d3a1fe82e567533639704260b54f53142f7c`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Vehicles3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics3d.Vehicles3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics3DVehicles3D final : public haylen::physics3d::Vehicles3DProvider {
  public:
    struct Answers {
        std::function<haylen::physics3d::Vehicles3DClient::WheeledOptions()> getDefaultWheeledOptions;
        std::function<haylen::physics3d::Vehicles3DClient::TrackedOptions()> getDefaultTrackedOptions;
        std::function<HaylenHandle(HaylenHandle world, HaylenOwner owner, const haylen::physics3d::Vehicles3DClient::WheeledOptions& options)> addWheeled;
        std::function<HaylenHandle(HaylenHandle world, HaylenOwner owner, const haylen::physics3d::Vehicles3DClient::TrackedOptions& options)> addTracked;
        std::function<void(HaylenHandle world, HaylenHandle vehicle)> remove;
        std::function<void(HaylenHandle world, HaylenSink vehicles)> listVehicles;
        std::function<haylen::physics3d::Vehicles3DClient::VehicleOfWorld(std::uint64_t tree, std::uint64_t node)> findOfNode;
        std::function<haylen::physics3d::Vehicles3DClient::Kind(HaylenHandle world, HaylenHandle vehicle)> getKind;
        std::function<haylen::physics3d::Vehicles3DClient::Input(HaylenHandle world, HaylenHandle vehicle)> getInput;
        std::function<void(HaylenHandle world, HaylenHandle vehicle, const haylen::physics3d::Vehicles3DClient::Input& input)> setInput;
        std::function<float(HaylenHandle world, HaylenHandle vehicle)> getSteering;
        std::function<float(HaylenHandle world, HaylenHandle vehicle)> getEngineRPM;
        std::function<std::int32_t(HaylenHandle world, HaylenHandle vehicle)> getGear;
        std::function<void(HaylenHandle world, HaylenHandle vehicle, std::int32_t gear)> setGear;
        std::function<std::uint64_t(HaylenHandle world, HaylenHandle vehicle)> getWheelCount;
        std::function<haylen::physics3d::WheeledVehicleMotion3DClient::WheelState(HaylenHandle world, HaylenHandle vehicle, std::uint64_t index)> getWheel;
        std::function<HaylenInstance(HaylenHandle world, HaylenHandle vehicle)> getInstance;
        std::function<haylen::physics3d::Vehicles3DClient::VehicleOfWorld(HaylenInstance instance)> fromInstance;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::physics3d::Vehicles3DClient::WheeledOptions getDefaultWheeledOptions() noexcept override {
        calls.emplace_back("getDefaultWheeledOptions");
        if (answers.getDefaultWheeledOptions) {
            return answers.getDefaultWheeledOptions();
        }
        return {};
    }

    [[nodiscard]] haylen::physics3d::Vehicles3DClient::TrackedOptions getDefaultTrackedOptions() noexcept override {
        calls.emplace_back("getDefaultTrackedOptions");
        if (answers.getDefaultTrackedOptions) {
            return answers.getDefaultTrackedOptions();
        }
        return {};
    }

    [[nodiscard]] HaylenHandle addWheeled(HaylenHandle world, HaylenOwner owner, const haylen::physics3d::Vehicles3DClient::WheeledOptions& options) override {
        calls.emplace_back("addWheeled");
        if (answers.addWheeled) {
            return answers.addWheeled(world, owner, options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle addTracked(HaylenHandle world, HaylenOwner owner, const haylen::physics3d::Vehicles3DClient::TrackedOptions& options) override {
        calls.emplace_back("addTracked");
        if (answers.addTracked) {
            return answers.addTracked(world, owner, options);
        }
        return {};
    }

    void remove(HaylenHandle world, HaylenHandle vehicle) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(world, vehicle);
        }
    }

    void listVehicles(HaylenHandle world, HaylenSink vehicles) override {
        calls.emplace_back("listVehicles");
        if (answers.listVehicles) {
            answers.listVehicles(world, vehicles);
        }
    }

    [[nodiscard]] haylen::physics3d::Vehicles3DClient::VehicleOfWorld findOfNode(std::uint64_t tree, std::uint64_t node) override {
        calls.emplace_back("findOfNode");
        if (answers.findOfNode) {
            return answers.findOfNode(tree, node);
        }
        return {};
    }

    [[nodiscard]] haylen::physics3d::Vehicles3DClient::Kind getKind(HaylenHandle world, HaylenHandle vehicle) override {
        calls.emplace_back("getKind");
        if (answers.getKind) {
            return answers.getKind(world, vehicle);
        }
        return {};
    }

    [[nodiscard]] haylen::physics3d::Vehicles3DClient::Input getInput(HaylenHandle world, HaylenHandle vehicle) override {
        calls.emplace_back("getInput");
        if (answers.getInput) {
            return answers.getInput(world, vehicle);
        }
        return {};
    }

    void setInput(HaylenHandle world, HaylenHandle vehicle, const haylen::physics3d::Vehicles3DClient::Input& input) override {
        calls.emplace_back("setInput");
        if (answers.setInput) {
            answers.setInput(world, vehicle, input);
        }
    }

    [[nodiscard]] float getSteering(HaylenHandle world, HaylenHandle vehicle) override {
        calls.emplace_back("getSteering");
        if (answers.getSteering) {
            return answers.getSteering(world, vehicle);
        }
        return {};
    }

    [[nodiscard]] float getEngineRPM(HaylenHandle world, HaylenHandle vehicle) override {
        calls.emplace_back("getEngineRPM");
        if (answers.getEngineRPM) {
            return answers.getEngineRPM(world, vehicle);
        }
        return {};
    }

    [[nodiscard]] std::int32_t getGear(HaylenHandle world, HaylenHandle vehicle) override {
        calls.emplace_back("getGear");
        if (answers.getGear) {
            return answers.getGear(world, vehicle);
        }
        return {};
    }

    void setGear(HaylenHandle world, HaylenHandle vehicle, std::int32_t gear) override {
        calls.emplace_back("setGear");
        if (answers.setGear) {
            answers.setGear(world, vehicle, gear);
        }
    }

    [[nodiscard]] std::uint64_t getWheelCount(HaylenHandle world, HaylenHandle vehicle) override {
        calls.emplace_back("getWheelCount");
        if (answers.getWheelCount) {
            return answers.getWheelCount(world, vehicle);
        }
        return {};
    }

    [[nodiscard]] haylen::physics3d::WheeledVehicleMotion3DClient::WheelState getWheel(HaylenHandle world, HaylenHandle vehicle, std::uint64_t index) override {
        calls.emplace_back("getWheel");
        if (answers.getWheel) {
            return answers.getWheel(world, vehicle, index);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world, HaylenHandle vehicle) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(world, vehicle);
        }
        return {};
    }

    [[nodiscard]] haylen::physics3d::Vehicles3DClient::VehicleOfWorld fromInstance(HaylenInstance instance) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance);
        }
        return {};
    }
};

} // namespace haylen::test
