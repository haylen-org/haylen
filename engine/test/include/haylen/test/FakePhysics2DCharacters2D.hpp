// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `0179e1e11d581c4f8426b3c7d18992a7b7063a743ebed0ea623c0d292ca964d3`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Characters2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics2d.Characters2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics2DCharacters2D final : public haylen::physics2d::Characters2DProvider {
  public:
    struct Answers {
        std::function<haylen::physics2d::Simulation2DClient::CharacterOptions()> getDefaultOptions;
        std::function<haylen::physics2d::Characters2DClient::RigidOptions()> getDefaultRigidOptions;
        std::function<HaylenHandle(HaylenHandle world, HaylenOwner owner, const haylen::physics2d::Simulation2DClient::CharacterOptions& options)> create;
        std::function<HaylenHandle(HaylenHandle world, HaylenOwner owner, const haylen::physics2d::Characters2DClient::RigidOptions& options)> createRigid;
        std::function<void(HaylenHandle character)> release;
        std::function<void(HaylenHandle world, HaylenSink characters)> listCharacters;
        std::function<HaylenHandle(HaylenHandle world, HaylenHandle body)> findOfBody;
        std::function<bool(HaylenHandle character)> isRigid;
        std::function<haylen::math::Vec2(HaylenHandle character, haylen::math::Vec2 delta)> move;
        std::function<haylen::math::Vec2(HaylenHandle character, haylen::math::Vec2 velocity)> clip;
        std::function<void(HaylenHandle character, float seconds)> dropThrough;
        std::function<haylen::math::Vec2(HaylenHandle character)> getVelocity;
        std::function<void(HaylenHandle character, haylen::math::Vec2 velocity)> setVelocity;
        std::function<void(HaylenHandle character, haylen::math::Vec2 position)> setPosition;
        std::function<haylen::physics2d::CharacterMotion2DClient::State(HaylenHandle character)> getState;
        std::function<haylen::physics2d::CharacterMotion2DClient::Ground(HaylenHandle character)> getGround;
        std::function<bool(HaylenHandle character, HaylenHandle shape)> switchShape;
        std::function<HaylenHandle(HaylenHandle character)> getBody;
        std::function<void(HaylenHandle character, const haylen::physics2d::CharacterMotion2DClient::Options& options)> configure;
        std::function<void(HaylenHandle character, const haylen::physics2d::Characters2DClient::RigidSettings& options)> configureRigid;
        std::function<HaylenInstance(HaylenHandle character)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance)> fromInstance;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::physics2d::Simulation2DClient::CharacterOptions getDefaultOptions() noexcept override {
        calls.emplace_back("getDefaultOptions");
        if (answers.getDefaultOptions) {
            return answers.getDefaultOptions();
        }
        return {};
    }

    [[nodiscard]] haylen::physics2d::Characters2DClient::RigidOptions getDefaultRigidOptions() noexcept override {
        calls.emplace_back("getDefaultRigidOptions");
        if (answers.getDefaultRigidOptions) {
            return answers.getDefaultRigidOptions();
        }
        return {};
    }

    [[nodiscard]] HaylenHandle create(HaylenHandle world, HaylenOwner owner, const haylen::physics2d::Simulation2DClient::CharacterOptions& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(world, owner, options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle createRigid(HaylenHandle world, HaylenOwner owner, const haylen::physics2d::Characters2DClient::RigidOptions& options) override {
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

    [[nodiscard]] haylen::math::Vec2 move(HaylenHandle character, haylen::math::Vec2 delta) override {
        calls.emplace_back("move");
        if (answers.move) {
            return answers.move(character, delta);
        }
        return {};
    }

    [[nodiscard]] haylen::math::Vec2 clip(HaylenHandle character, haylen::math::Vec2 velocity) override {
        calls.emplace_back("clip");
        if (answers.clip) {
            return answers.clip(character, velocity);
        }
        return {};
    }

    void dropThrough(HaylenHandle character, float seconds) override {
        calls.emplace_back("dropThrough");
        if (answers.dropThrough) {
            answers.dropThrough(character, seconds);
        }
    }

    [[nodiscard]] haylen::math::Vec2 getVelocity(HaylenHandle character) override {
        calls.emplace_back("getVelocity");
        if (answers.getVelocity) {
            return answers.getVelocity(character);
        }
        return {};
    }

    void setVelocity(HaylenHandle character, haylen::math::Vec2 velocity) override {
        calls.emplace_back("setVelocity");
        if (answers.setVelocity) {
            answers.setVelocity(character, velocity);
        }
    }

    void setPosition(HaylenHandle character, haylen::math::Vec2 position) override {
        calls.emplace_back("setPosition");
        if (answers.setPosition) {
            answers.setPosition(character, position);
        }
    }

    [[nodiscard]] haylen::physics2d::CharacterMotion2DClient::State getState(HaylenHandle character) override {
        calls.emplace_back("getState");
        if (answers.getState) {
            return answers.getState(character);
        }
        return {};
    }

    [[nodiscard]] haylen::physics2d::CharacterMotion2DClient::Ground getGround(HaylenHandle character) override {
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

    void configure(HaylenHandle character, const haylen::physics2d::CharacterMotion2DClient::Options& options) override {
        calls.emplace_back("configure");
        if (answers.configure) {
            answers.configure(character, options);
        }
    }

    void configureRigid(HaylenHandle character, const haylen::physics2d::Characters2DClient::RigidSettings& options) override {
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
