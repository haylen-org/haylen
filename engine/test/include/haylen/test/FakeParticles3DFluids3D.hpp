// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `64116ede98d903f7e6b2e2f588cfeba3bb758a7c63464f983efe6c5caf397bac`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/particles/Fluids3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.particles3d.Fluids3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeParticles3DFluids3D final : public haylen::particles3d::Fluids3DProvider {
  public:
    struct Answers {
        std::function<haylen::particles3d::Fluids3DClient::Options()> getDefaults;
        std::function<HaylenHandle(HaylenOwner owner, const haylen::particles3d::Fluids3DClient::Options& options)> create;
        std::function<haylen::particles3d::Fluids3DClient::Description(HaylenHandle fluid)> describe;
        std::function<void(HaylenHandle fluid, float deltaSeconds)> update;
        std::function<bool(HaylenHandle fluid, haylen::math::Vec3 position, haylen::math::Vec3 velocity)> spawn;
        std::function<std::uint32_t(HaylenHandle fluid, haylen::math::Box3D area, haylen::math::Vec3 velocity)> fill;
        std::function<void(HaylenHandle fluid)> clear;
        std::function<void(HaylenHandle fluid, std::span<const HaylenParticles3DFluids3DObstacle> obstacles)> setObstacles;
        std::function<void(HaylenHandle fluid, const haylen::procedural3d::Generators3DClient::Field& field, haylen::math::Vec3 position)> setCollisionField;
        std::function<void(HaylenHandle fluid)> clearCollisionField;
        std::function<void(HaylenHandle fluid, haylen::math::Vec3 gravity)> setGravity;
        std::function<void(HaylenHandle fluid, float viscosity)> setViscosity;
        std::function<HaylenHandle(HaylenHandle fluid, HaylenOwner owner)> getMesh;
        std::function<std::uint32_t(HaylenHandle fluid, varn_dataview* positions)> readPositions;
        std::function<HaylenInstance(HaylenHandle fluid)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle fluid)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::particles3d::Fluids3DClient::Options getDefaults() noexcept override {
        calls.emplace_back("getDefaults");
        if (answers.getDefaults) {
            return answers.getDefaults();
        }
        return {};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::particles3d::Fluids3DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    [[nodiscard]] haylen::particles3d::Fluids3DClient::Description describe(HaylenHandle fluid) override {
        calls.emplace_back("describe");
        if (answers.describe) {
            return answers.describe(fluid);
        }
        return {};
    }

    void update(HaylenHandle fluid, float deltaSeconds) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(fluid, deltaSeconds);
        }
    }

    [[nodiscard]] bool spawn(HaylenHandle fluid, haylen::math::Vec3 position, haylen::math::Vec3 velocity) override {
        calls.emplace_back("spawn");
        if (answers.spawn) {
            return answers.spawn(fluid, position, velocity);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t fill(HaylenHandle fluid, haylen::math::Box3D area, haylen::math::Vec3 velocity) override {
        calls.emplace_back("fill");
        if (answers.fill) {
            return answers.fill(fluid, area, velocity);
        }
        return {};
    }

    void clear(HaylenHandle fluid) override {
        calls.emplace_back("clear");
        if (answers.clear) {
            answers.clear(fluid);
        }
    }

    void setObstacles(HaylenHandle fluid, std::span<const HaylenParticles3DFluids3DObstacle> obstacles) override {
        calls.emplace_back("setObstacles");
        if (answers.setObstacles) {
            answers.setObstacles(fluid, obstacles);
        }
    }

    void setCollisionField(HaylenHandle fluid, const haylen::procedural3d::Generators3DClient::Field& field, haylen::math::Vec3 position) override {
        calls.emplace_back("setCollisionField");
        if (answers.setCollisionField) {
            answers.setCollisionField(fluid, field, position);
        }
    }

    void clearCollisionField(HaylenHandle fluid) override {
        calls.emplace_back("clearCollisionField");
        if (answers.clearCollisionField) {
            answers.clearCollisionField(fluid);
        }
    }

    void setGravity(HaylenHandle fluid, haylen::math::Vec3 gravity) override {
        calls.emplace_back("setGravity");
        if (answers.setGravity) {
            answers.setGravity(fluid, gravity);
        }
    }

    void setViscosity(HaylenHandle fluid, float viscosity) override {
        calls.emplace_back("setViscosity");
        if (answers.setViscosity) {
            answers.setViscosity(fluid, viscosity);
        }
    }

    [[nodiscard]] HaylenHandle getMesh(HaylenHandle fluid, HaylenOwner owner) override {
        calls.emplace_back("getMesh");
        if (answers.getMesh) {
            return answers.getMesh(fluid, owner);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t readPositions(HaylenHandle fluid, varn_dataview* positions) override {
        calls.emplace_back("readPositions");
        if (answers.readPositions) {
            return answers.readPositions(fluid, positions);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle fluid) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(fluid);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance, owner);
        }
        return {};
    }

    void release(HaylenHandle fluid) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(fluid);
        }
    }
};

} // namespace haylen::test
