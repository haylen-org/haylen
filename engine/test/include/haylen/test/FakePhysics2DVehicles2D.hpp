// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `79fd4e6c2eb2b1fc7b65183e1f757901f4d204f07d0860a4a97ca30f6381d472`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Vehicles2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics2d.Vehicles2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics2DVehicles2D final : public haylen::physics2d::Vehicles2DProvider {
  public:
    struct Answers {
        std::function<haylen::physics2d::Vehicles2DClient::Options()> getDefaultOptions;
        std::function<haylen::physics2d::Vehicles2DClient::TopDownOptions()> getDefaultTopDownOptions;
        std::function<HaylenHandle(HaylenHandle world, HaylenOwner owner, const haylen::physics2d::Vehicles2DClient::Options& options)> add;
        std::function<HaylenHandle(HaylenHandle world, HaylenOwner owner, const haylen::physics2d::Vehicles2DClient::TopDownOptions& options)> addTopDown;
        std::function<void(HaylenHandle world, HaylenHandle vehicle)> remove;
        std::function<void(HaylenHandle world, HaylenSink vehicles)> listVehicles;
        std::function<haylen::physics2d::Vehicles2DClient::Kind(HaylenHandle world, HaylenHandle vehicle)> getKind;
        std::function<haylen::physics2d::Vehicles2DClient::Input(HaylenHandle world, HaylenHandle vehicle)> getInput;
        std::function<void(HaylenHandle world, HaylenHandle vehicle, const haylen::physics2d::Vehicles2DClient::Input& input)> setInput;
        std::function<haylen::physics2d::Vehicles2DClient::State(HaylenHandle world, HaylenHandle vehicle)> getState;
        std::function<haylen::physics2d::Vehicles2DClient::Wheels(HaylenHandle world, HaylenHandle vehicle)> getWheels;
        std::function<HaylenInstance(HaylenHandle world, HaylenHandle vehicle)> getInstance;
        std::function<haylen::physics2d::Vehicles2DClient::VehicleOfWorld(HaylenInstance instance)> fromInstance;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::physics2d::Vehicles2DClient::Options getDefaultOptions() noexcept override {
        calls.emplace_back("getDefaultOptions");
        if (answers.getDefaultOptions) {
            return answers.getDefaultOptions();
        }
        return {};
    }

    [[nodiscard]] haylen::physics2d::Vehicles2DClient::TopDownOptions getDefaultTopDownOptions() noexcept override {
        calls.emplace_back("getDefaultTopDownOptions");
        if (answers.getDefaultTopDownOptions) {
            return answers.getDefaultTopDownOptions();
        }
        return {};
    }

    [[nodiscard]] HaylenHandle add(HaylenHandle world, HaylenOwner owner, const haylen::physics2d::Vehicles2DClient::Options& options) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(world, owner, options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle addTopDown(HaylenHandle world, HaylenOwner owner, const haylen::physics2d::Vehicles2DClient::TopDownOptions& options) override {
        calls.emplace_back("addTopDown");
        if (answers.addTopDown) {
            return answers.addTopDown(world, owner, options);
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

    [[nodiscard]] haylen::physics2d::Vehicles2DClient::Kind getKind(HaylenHandle world, HaylenHandle vehicle) override {
        calls.emplace_back("getKind");
        if (answers.getKind) {
            return answers.getKind(world, vehicle);
        }
        return {};
    }

    [[nodiscard]] haylen::physics2d::Vehicles2DClient::Input getInput(HaylenHandle world, HaylenHandle vehicle) override {
        calls.emplace_back("getInput");
        if (answers.getInput) {
            return answers.getInput(world, vehicle);
        }
        return {};
    }

    void setInput(HaylenHandle world, HaylenHandle vehicle, const haylen::physics2d::Vehicles2DClient::Input& input) override {
        calls.emplace_back("setInput");
        if (answers.setInput) {
            answers.setInput(world, vehicle, input);
        }
    }

    [[nodiscard]] haylen::physics2d::Vehicles2DClient::State getState(HaylenHandle world, HaylenHandle vehicle) override {
        calls.emplace_back("getState");
        if (answers.getState) {
            return answers.getState(world, vehicle);
        }
        return {};
    }

    [[nodiscard]] haylen::physics2d::Vehicles2DClient::Wheels getWheels(HaylenHandle world, HaylenHandle vehicle) override {
        calls.emplace_back("getWheels");
        if (answers.getWheels) {
            return answers.getWheels(world, vehicle);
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

    [[nodiscard]] haylen::physics2d::Vehicles2DClient::VehicleOfWorld fromInstance(HaylenInstance instance) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance);
        }
        return {};
    }
};

} // namespace haylen::test
