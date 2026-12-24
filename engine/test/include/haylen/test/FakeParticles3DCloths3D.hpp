// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `31d202d71370e3dcad6c39010d21f693a35a5139e7707c0965e345805cb31820`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/particles/Cloths3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.particles3d.Cloths3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeParticles3DCloths3D final : public haylen::particles3d::Cloths3DProvider {
  public:
    struct Answers {
        std::function<haylen::particles3d::Cloths3DClient::Options()> getDefaults;
        std::function<HaylenHandle(HaylenOwner owner, const haylen::particles3d::Cloths3DClient::Options& options)> create;
        std::function<haylen::particles3d::Cloths3DClient::Description(HaylenHandle cloth)> describe;
        std::function<void(HaylenHandle cloth, float deltaSeconds)> update;
        std::function<void(HaylenHandle cloth, haylen::math::Vec3 position, haylen::math::Quat rotation)> setPose;
        std::function<void(HaylenHandle cloth)> releasePins;
        std::function<void(HaylenHandle cloth)> restart;
        std::function<void(HaylenHandle cloth, std::span<const HaylenParticles3DCloths3DObstacle> obstacles)> setObstacles;
        std::function<void(HaylenHandle cloth, const haylen::procedural3d::Generators3DClient::Field& field, haylen::math::Vec3 position)> setCollisionField;
        std::function<void(HaylenHandle cloth)> clearCollisionField;
        std::function<void(HaylenHandle cloth, haylen::math::Vec3 gravity)> setGravity;
        std::function<void(HaylenHandle cloth, haylen::math::Vec3 wind)> setWind;
        std::function<void(HaylenHandle cloth, float gusts)> setGusts;
        std::function<HaylenHandle(HaylenHandle cloth, HaylenOwner owner)> getMesh;
        std::function<std::uint32_t(HaylenHandle cloth, varn_dataview* positions)> readPositions;
        std::function<HaylenInstance(HaylenHandle cloth)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle cloth)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::particles3d::Cloths3DClient::Options getDefaults() noexcept override {
        calls.emplace_back("getDefaults");
        if (answers.getDefaults) {
            return answers.getDefaults();
        }
        return {};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::particles3d::Cloths3DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    [[nodiscard]] haylen::particles3d::Cloths3DClient::Description describe(HaylenHandle cloth) override {
        calls.emplace_back("describe");
        if (answers.describe) {
            return answers.describe(cloth);
        }
        return {};
    }

    void update(HaylenHandle cloth, float deltaSeconds) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(cloth, deltaSeconds);
        }
    }

    void setPose(HaylenHandle cloth, haylen::math::Vec3 position, haylen::math::Quat rotation) override {
        calls.emplace_back("setPose");
        if (answers.setPose) {
            answers.setPose(cloth, position, rotation);
        }
    }

    void releasePins(HaylenHandle cloth) override {
        calls.emplace_back("releasePins");
        if (answers.releasePins) {
            answers.releasePins(cloth);
        }
    }

    void restart(HaylenHandle cloth) override {
        calls.emplace_back("restart");
        if (answers.restart) {
            answers.restart(cloth);
        }
    }

    void setObstacles(HaylenHandle cloth, std::span<const HaylenParticles3DCloths3DObstacle> obstacles) override {
        calls.emplace_back("setObstacles");
        if (answers.setObstacles) {
            answers.setObstacles(cloth, obstacles);
        }
    }

    void setCollisionField(HaylenHandle cloth, const haylen::procedural3d::Generators3DClient::Field& field, haylen::math::Vec3 position) override {
        calls.emplace_back("setCollisionField");
        if (answers.setCollisionField) {
            answers.setCollisionField(cloth, field, position);
        }
    }

    void clearCollisionField(HaylenHandle cloth) override {
        calls.emplace_back("clearCollisionField");
        if (answers.clearCollisionField) {
            answers.clearCollisionField(cloth);
        }
    }

    void setGravity(HaylenHandle cloth, haylen::math::Vec3 gravity) override {
        calls.emplace_back("setGravity");
        if (answers.setGravity) {
            answers.setGravity(cloth, gravity);
        }
    }

    void setWind(HaylenHandle cloth, haylen::math::Vec3 wind) override {
        calls.emplace_back("setWind");
        if (answers.setWind) {
            answers.setWind(cloth, wind);
        }
    }

    void setGusts(HaylenHandle cloth, float gusts) override {
        calls.emplace_back("setGusts");
        if (answers.setGusts) {
            answers.setGusts(cloth, gusts);
        }
    }

    [[nodiscard]] HaylenHandle getMesh(HaylenHandle cloth, HaylenOwner owner) override {
        calls.emplace_back("getMesh");
        if (answers.getMesh) {
            return answers.getMesh(cloth, owner);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t readPositions(HaylenHandle cloth, varn_dataview* positions) override {
        calls.emplace_back("readPositions");
        if (answers.readPositions) {
            return answers.readPositions(cloth, positions);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle cloth) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(cloth);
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

    void release(HaylenHandle cloth) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(cloth);
        }
    }
};

} // namespace haylen::test
