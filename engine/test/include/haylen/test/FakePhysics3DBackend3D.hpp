// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `7ff5dacf0c98f44ab81b8cc325f9f95d6ed5be90e60255dce030d1de5408e363`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Backend3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.physics3d.Backend3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics3DBackend3D final : public haylen::physics3d::Backend3DProvider {
  public:
    struct Answers {
        std::function<std::string_view()> getName;
        std::function<haylen::physics3d::PhysicsCapabilities3D()> getCapabilities;
        std::function<haylen::physics3d::Simulation3DClient(const haylen::physics3d::Simulation3DClient::Settings& options)> createSimulation;
        std::function<haylen::physics3d::Shape3DClient(const haylen::physics3d::Backend3DClient::ShapeSettings& options)> createShape;
        std::function<haylen::physics3d::SoftBodyShape3DClient(const haylen::physics3d::Backend3DClient::SoftBodyShapeSettings& options)> createSoftBodyShape;
    };

    FakePhysics3DBackend3D() : Backend3DProvider(this) {}

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view getName() noexcept override {
        calls.emplace_back("getName");
        if (answers.getName) {
            return answers.getName();
        }
        return {};
    }

    [[nodiscard]] haylen::physics3d::PhysicsCapabilities3D getCapabilities() noexcept override {
        calls.emplace_back("getCapabilities");
        if (answers.getCapabilities) {
            return answers.getCapabilities();
        }
        return haylen::physics3d::Backend3DProvider::getCapabilities();
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient createSimulation(const haylen::physics3d::Simulation3DClient::Settings& options) override {
        calls.emplace_back("createSimulation");
        if (answers.createSimulation) {
            return answers.createSimulation(options);
        }
        return {};
    }

    [[nodiscard]] haylen::physics3d::Shape3DClient createShape(const haylen::physics3d::Backend3DClient::ShapeSettings& options) override {
        calls.emplace_back("createShape");
        if (answers.createShape) {
            return answers.createShape(options);
        }
        return {};
    }

    [[nodiscard]] haylen::physics3d::SoftBodyShape3DClient createSoftBodyShape(const haylen::physics3d::Backend3DClient::SoftBodyShapeSettings& options) override {
        calls.emplace_back("createSoftBodyShape");
        if (answers.createSoftBodyShape) {
            return answers.createSoftBodyShape(options);
        }
        return haylen::physics3d::Backend3DProvider::createSoftBodyShape(options);
    }
};

} // namespace haylen::test
