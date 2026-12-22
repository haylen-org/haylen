// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `ee5e433fb22be7fd6df4720202f03e60668b033ea4dc4273159bf9e8acd48003`.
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
        std::function<haylen::physics3d::Simulation3DClient(const haylen::physics3d::Simulation3DClient::Settings& options)> createSimulation;
        std::function<haylen::physics3d::Shape3DClient(const haylen::physics3d::Backend3DClient::ShapeSettings& options)> createShape;
        std::function<haylen::physics3d::SoftBodyShape3DClient(const haylen::physics3d::Backend3DClient::SoftBodyShapeSettings& options)> createSoftBodyShape;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view getName() noexcept override {
        calls.emplace_back("getName");
        if (answers.getName) {
            return answers.getName();
        }
        return {};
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
        return {};
    }
};

} // namespace haylen::test
