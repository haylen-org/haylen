// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `6067614b3b628e5e74aa21c4ffa3f0c657acaddbf842668d54087c192d1f3dd6`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/AnimatedBatches2DProvider.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics2d.AnimatedBatches2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics2DAnimatedBatches2D final : public haylen::graphics2d::AnimatedBatches2DProvider {
  public:
    struct Answers {
        std::function<haylen::graphics2d::AnimatedBatches2DClient::Sprite()> getDefaults;
        std::function<haylen::graphics2d::AnimatedBatches2DClient::Draw()> getDefaultDraw;
        std::function<HaylenHandle(HaylenOwner owner, const haylen::graphics2d::AnimatedBatches2DClient::Options& options)> create;
        std::function<void(HaylenHandle batch, std::string_view name, HaylenHandle atlas, std::string_view animation)> addAnimation;
        std::function<void(HaylenHandle batch, HaylenSink animations)> getAnimations;
        std::function<void(HaylenHandle batch, std::uint32_t count)> reserve;
        std::function<std::uint32_t(HaylenHandle batch, const haylen::graphics2d::AnimatedBatches2DClient::Sprite& sprite, std::uint32_t count)> add;
        std::function<void(HaylenHandle batch, std::uint32_t sprite, const haylen::graphics2d::AnimatedBatches2DClient::Sprite& value)> set;
        std::function<haylen::graphics2d::AnimatedBatches2DClient::Sprite(HaylenHandle batch, std::uint32_t sprite)> get;
        std::function<haylen::graphics2d::AnimatedBatches2DClient::State(HaylenHandle batch, std::uint32_t sprite)> getState;
        std::function<std::uint32_t(HaylenHandle batch)> getCount;
        std::function<void(HaylenHandle batch, std::span<const uint32_t> sprites)> remove;
        std::function<void(HaylenHandle batch)> clear;
        std::function<void(HaylenHandle batch, std::span<const uint32_t> fields, std::uint32_t first, varn_dataview* values)> writeFields;
        std::function<void(HaylenHandle batch, std::span<const uint32_t> fields, std::uint32_t first, varn_dataview* values)> readFields;
        std::function<void(HaylenHandle batch, std::uint32_t first, std::span<const float> speeds)> setSpeeds;
        std::function<void(HaylenHandle batch, std::uint32_t first, std::span<const HaylenVec2> scales)> setScales;
        std::function<void(HaylenHandle batch, std::uint32_t first, std::span<const HaylenGraphics2DAnimatedBatches2DPartColors> colors)> setPartColors;
        std::function<void(HaylenHandle batch, std::span<const uint32_t> sprites, std::string_view animation)> play;
        std::function<void(HaylenHandle batch, std::span<const uint32_t> sprites, std::string_view animation)> restart;
        std::function<void(HaylenHandle batch, std::uint32_t first, std::span<const double> times)> seek;
        std::function<void(HaylenHandle batch, float deltaSeconds)> update;
        std::function<void(HaylenHandle batch, std::uint32_t ticks)> step;
        std::function<void(HaylenHandle batch, HaylenCallback heard, HaylenOwner owner)> listen;
        std::function<void(HaylenHandle batch, const haylen::graphics2d::AnimatedBatches2DClient::Draw& options)> draw;
        std::function<HaylenHandle(HaylenHandle batch, std::uint32_t sprite, HaylenHandle graph, HaylenOwner owner)> makeStateGraphPlayer;
        std::function<HaylenHandle(HaylenHandle batch, HaylenOwner owner)> getTexture;
        std::function<HaylenInstance(HaylenHandle batch)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle batch)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::graphics2d::AnimatedBatches2DClient::Sprite getDefaults() noexcept override {
        calls.emplace_back("getDefaults");
        if (answers.getDefaults) {
            return answers.getDefaults();
        }
        return {};
    }

    [[nodiscard]] haylen::graphics2d::AnimatedBatches2DClient::Draw getDefaultDraw() noexcept override {
        calls.emplace_back("getDefaultDraw");
        if (answers.getDefaultDraw) {
            return answers.getDefaultDraw();
        }
        return {};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::graphics2d::AnimatedBatches2DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void addAnimation(HaylenHandle batch, std::string_view name, HaylenHandle atlas, std::string_view animation) override {
        calls.emplace_back("addAnimation");
        if (answers.addAnimation) {
            answers.addAnimation(batch, name, atlas, animation);
        }
    }

    void getAnimations(HaylenHandle batch, HaylenSink animations) override {
        calls.emplace_back("getAnimations");
        if (answers.getAnimations) {
            answers.getAnimations(batch, animations);
        }
    }

    void reserve(HaylenHandle batch, std::uint32_t count) override {
        calls.emplace_back("reserve");
        if (answers.reserve) {
            answers.reserve(batch, count);
        }
    }

    [[nodiscard]] std::uint32_t add(HaylenHandle batch, const haylen::graphics2d::AnimatedBatches2DClient::Sprite& sprite, std::uint32_t count) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(batch, sprite, count);
        }
        return {};
    }

    void set(HaylenHandle batch, std::uint32_t sprite, const haylen::graphics2d::AnimatedBatches2DClient::Sprite& value) override {
        calls.emplace_back("set");
        if (answers.set) {
            answers.set(batch, sprite, value);
        }
    }

    [[nodiscard]] haylen::graphics2d::AnimatedBatches2DClient::Sprite get(HaylenHandle batch, std::uint32_t sprite) override {
        calls.emplace_back("get");
        if (answers.get) {
            return answers.get(batch, sprite);
        }
        return {};
    }

    [[nodiscard]] haylen::graphics2d::AnimatedBatches2DClient::State getState(HaylenHandle batch, std::uint32_t sprite) override {
        calls.emplace_back("getState");
        if (answers.getState) {
            return answers.getState(batch, sprite);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t getCount(HaylenHandle batch) override {
        calls.emplace_back("getCount");
        if (answers.getCount) {
            return answers.getCount(batch);
        }
        return {};
    }

    void remove(HaylenHandle batch, std::span<const uint32_t> sprites) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(batch, sprites);
        }
    }

    void clear(HaylenHandle batch) override {
        calls.emplace_back("clear");
        if (answers.clear) {
            answers.clear(batch);
        }
    }

    void writeFields(HaylenHandle batch, std::span<const uint32_t> fields, std::uint32_t first, varn_dataview* values) override {
        calls.emplace_back("writeFields");
        if (answers.writeFields) {
            answers.writeFields(batch, fields, first, values);
        }
    }

    void readFields(HaylenHandle batch, std::span<const uint32_t> fields, std::uint32_t first, varn_dataview* values) override {
        calls.emplace_back("readFields");
        if (answers.readFields) {
            answers.readFields(batch, fields, first, values);
        }
    }

    void setSpeeds(HaylenHandle batch, std::uint32_t first, std::span<const float> speeds) override {
        calls.emplace_back("setSpeeds");
        if (answers.setSpeeds) {
            answers.setSpeeds(batch, first, speeds);
        }
    }

    void setScales(HaylenHandle batch, std::uint32_t first, std::span<const HaylenVec2> scales) override {
        calls.emplace_back("setScales");
        if (answers.setScales) {
            answers.setScales(batch, first, scales);
        }
    }

    void setPartColors(HaylenHandle batch, std::uint32_t first, std::span<const HaylenGraphics2DAnimatedBatches2DPartColors> colors) override {
        calls.emplace_back("setPartColors");
        if (answers.setPartColors) {
            answers.setPartColors(batch, first, colors);
        }
    }

    void play(HaylenHandle batch, std::span<const uint32_t> sprites, std::string_view animation) override {
        calls.emplace_back("play");
        if (answers.play) {
            answers.play(batch, sprites, animation);
        }
    }

    void restart(HaylenHandle batch, std::span<const uint32_t> sprites, std::string_view animation) override {
        calls.emplace_back("restart");
        if (answers.restart) {
            answers.restart(batch, sprites, animation);
        }
    }

    void seek(HaylenHandle batch, std::uint32_t first, std::span<const double> times) override {
        calls.emplace_back("seek");
        if (answers.seek) {
            answers.seek(batch, first, times);
        }
    }

    void update(HaylenHandle batch, float deltaSeconds) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(batch, deltaSeconds);
        }
    }

    void step(HaylenHandle batch, std::uint32_t ticks) override {
        calls.emplace_back("step");
        if (answers.step) {
            answers.step(batch, ticks);
        }
    }

    void listen(HaylenHandle batch, HaylenCallback heard, HaylenOwner owner) override {
        calls.emplace_back("listen");
        if (answers.listen) {
            answers.listen(batch, heard, owner);
            return;
        }
        haylen::core::ContractCallback(heard).release();
    }

    void draw(HaylenHandle batch, const haylen::graphics2d::AnimatedBatches2DClient::Draw& options) override {
        calls.emplace_back("draw");
        if (answers.draw) {
            answers.draw(batch, options);
        }
    }

    [[nodiscard]] HaylenHandle makeStateGraphPlayer(HaylenHandle batch, std::uint32_t sprite, HaylenHandle graph, HaylenOwner owner) override {
        calls.emplace_back("makeStateGraphPlayer");
        if (answers.makeStateGraphPlayer) {
            return answers.makeStateGraphPlayer(batch, sprite, graph, owner);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle getTexture(HaylenHandle batch, HaylenOwner owner) override {
        calls.emplace_back("getTexture");
        if (answers.getTexture) {
            return answers.getTexture(batch, owner);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle batch) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(batch);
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

    void release(HaylenHandle batch) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(batch);
        }
    }
};

} // namespace haylen::test
