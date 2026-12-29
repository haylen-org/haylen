// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `bb9da43efcfe1960a755d8c0c78e13f45b697b5d983b76906db77a0cca18d624`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Characters3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics3d.Characters3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics3DCharacters3D final : public haylen::physics3d::Characters3DProvider {
  public:
    struct Answers {
        std::function<haylen::physics3d::Characters3DClient::Options()> getDefaultOptions;
        std::function<haylen::physics3d::Characters3DClient::RigidOptions()> getDefaultRigidOptions;
        std::function<HaylenHandle(HaylenHandle world, HaylenOwner owner, const haylen::physics3d::Characters3DClient::Options& options)> create;
        std::function<HaylenHandle(HaylenHandle world, HaylenOwner owner, const haylen::physics3d::Characters3DClient::RigidOptions& options)> createRigid;
        std::function<void(HaylenHandle character)> release;
        std::function<void(HaylenHandle world, HaylenSink characters)> listCharacters;
        std::function<HaylenHandle(HaylenHandle world, HaylenHandle body)> findOfBody;
        std::function<bool(HaylenHandle character)> isRigid;
        std::function<haylen::math::Vec3(HaylenHandle character)> getVelocity;
        std::function<void(HaylenHandle character, haylen::math::Vec3 velocity)> setVelocity;
        std::function<void(HaylenHandle character, float seconds)> update;
        std::function<haylen::physics3d::BodyTransform3D(HaylenHandle character)> getTransform;
        std::function<void(HaylenHandle character, const haylen::physics3d::BodyTransform3D& transform)> setTransform;
        std::function<haylen::physics3d::CharacterMotion3DClient::Ground(HaylenHandle character)> getGround;
        std::function<bool(HaylenHandle character, HaylenHandle shape)> switchShape;
        std::function<HaylenHandle(HaylenHandle character)> getBody;
        std::function<void(HaylenHandle character, const haylen::physics3d::Characters3DClient::Options& options)> configure;
        std::function<void(HaylenHandle character, const haylen::physics3d::Characters3DClient::RigidSettings& options)> configureRigid;
        std::function<HaylenInstance(HaylenHandle character)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance)> fromInstance;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::physics3d::Characters3DClient::Options getDefaultOptions() noexcept override {
        calls.emplace_back("getDefaultOptions");
        if (answers.getDefaultOptions) {
            return answers.getDefaultOptions();
        }
        return {};
    }

    [[nodiscard]] haylen::physics3d::Characters3DClient::RigidOptions getDefaultRigidOptions() noexcept override {
        calls.emplace_back("getDefaultRigidOptions");
        if (answers.getDefaultRigidOptions) {
            return answers.getDefaultRigidOptions();
        }
        return {};
    }

    [[nodiscard]] HaylenHandle create(HaylenHandle world, HaylenOwner owner, const haylen::physics3d::Characters3DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(world, owner, options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle createRigid(HaylenHandle world, HaylenOwner owner, const haylen::physics3d::Characters3DClient::RigidOptions& options) override {
        calls.emplace_back("createRigid");
        if (answers.createRigid) {
            return answers.createRigid(world, owner, options);
        }
        return {};
    }

    void release(HaylenHandle character) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(character);
        }
    }

    void listCharacters(HaylenHandle world, HaylenSink characters) override {
        calls.emplace_back("listCharacters");
        if (answers.listCharacters) {
            answers.listCharacters(world, characters);
        }
    }

    [[nodiscard]] HaylenHandle findOfBody(HaylenHandle world, HaylenHandle body) override {
        calls.emplace_back("findOfBody");
        if (answers.findOfBody) {
            return answers.findOfBody(world, body);
        }
        return {};
    }

    [[nodiscard]] bool isRigid(HaylenHandle character) override {
        calls.emplace_back("isRigid");
        if (answers.isRigid) {
            return answers.isRigid(character);
        }
        return {};
    }

    [[nodiscard]] haylen::math::Vec3 getVelocity(HaylenHandle character) override {
        calls.emplace_back("getVelocity");
        if (answers.getVelocity) {
            return answers.getVelocity(character);
        }
        return {};
    }

    void setVelocity(HaylenHandle character, haylen::math::Vec3 velocity) override {
        calls.emplace_back("setVelocity");
        if (answers.setVelocity) {
            answers.setVelocity(character, velocity);
        }
    }

    void update(HaylenHandle character, float seconds) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(character, seconds);
        }
    }

    [[nodiscard]] haylen::physics3d::BodyTransform3D getTransform(HaylenHandle character) override {
        calls.emplace_back("getTransform");
        if (answers.getTransform) {
            return answers.getTransform(character);
        }
        return {};
    }

    void setTransform(HaylenHandle character, const haylen::physics3d::BodyTransform3D& transform) override {
        calls.emplace_back("setTransform");
        if (answers.setTransform) {
            answers.setTransform(character, transform);
        }
    }

    [[nodiscard]] haylen::physics3d::CharacterMotion3DClient::Ground getGround(HaylenHandle character) override {
        calls.emplace_back("getGround");
        if (answers.getGround) {
            return answers.getGround(character);
        }
        return {};
    }

    [[nodiscard]] bool switchShape(HaylenHandle character, HaylenHandle shape) override {
        calls.emplace_back("switchShape");
        if (answers.switchShape) {
            return answers.switchShape(character, shape);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle getBody(HaylenHandle character) override {
        calls.emplace_back("getBody");
        if (answers.getBody) {
            return answers.getBody(character);
        }
        return {};
    }

    void configure(HaylenHandle character, const haylen::physics3d::Characters3DClient::Options& options) override {
        calls.emplace_back("configure");
        if (answers.configure) {
            answers.configure(character, options);
        }
    }

    void configureRigid(HaylenHandle character, const haylen::physics3d::Characters3DClient::RigidSettings& options) override {
        calls.emplace_back("configureRigid");
        if (answers.configureRigid) {
            answers.configureRigid(character, options);
        }
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle character) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(character);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance);
        }
        return {};
    }
};

} // namespace haylen::test
