// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `87542afaf999fb3d4eceeff0a1e33420626f8bd16107e370596fac27c7450071`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ai/InfluenceMapsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ai.InfluenceMaps`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAiInfluenceMaps final : public haylen::ai::InfluenceMapsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::ai::InfluenceMapsClient::Options& options)> create;
        std::function<void(HaylenHandle map)> release;
        std::function<float(HaylenHandle map, std::int32_t column, std::int32_t row)> getCell;
        std::function<void(HaylenHandle map, std::int32_t column, std::int32_t row, float value)> setCell;
        std::function<float(HaylenHandle map, haylen::math::Vec2 position)> sample;
        std::function<void(HaylenHandle map, haylen::math::Vec2 center, float strength, float radius, haylen::ai::Falloff falloff)> stamp;
        std::function<void(HaylenHandle map, float decay, float momentum)> propagate;
        std::function<void(HaylenHandle map, float factor)> scale;
        std::function<void(HaylenHandle map, HaylenHandle other, float weight)> addMap;
        std::function<void(HaylenHandle map, float value)> fill;
        std::function<haylen::ai::InfluenceMapsClient::Spot(HaylenHandle map, haylen::math::Vec2 center, float radius)> findHighest;
        std::function<haylen::ai::InfluenceMapsClient::Spot(HaylenHandle map, haylen::math::Vec2 center, float radius)> findLowest;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::ai::InfluenceMapsClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void release(HaylenHandle map) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(map);
        }
    }

    [[nodiscard]] float getCell(HaylenHandle map, std::int32_t column, std::int32_t row) override {
        calls.emplace_back("getCell");
        if (answers.getCell) {
            return answers.getCell(map, column, row);
        }
        return {};
    }

    void setCell(HaylenHandle map, std::int32_t column, std::int32_t row, float value) override {
        calls.emplace_back("setCell");
        if (answers.setCell) {
            answers.setCell(map, column, row, value);
        }
    }

    [[nodiscard]] float sample(HaylenHandle map, haylen::math::Vec2 position) override {
        calls.emplace_back("sample");
        if (answers.sample) {
            return answers.sample(map, position);
        }
        return {};
    }

    void stamp(HaylenHandle map, haylen::math::Vec2 center, float strength, float radius, haylen::ai::Falloff falloff) override {
        calls.emplace_back("stamp");
        if (answers.stamp) {
            answers.stamp(map, center, strength, radius, falloff);
        }
    }

    void propagate(HaylenHandle map, float decay, float momentum) override {
        calls.emplace_back("propagate");
        if (answers.propagate) {
            answers.propagate(map, decay, momentum);
        }
    }

    void scale(HaylenHandle map, float factor) override {
        calls.emplace_back("scale");
        if (answers.scale) {
            answers.scale(map, factor);
        }
    }

    void addMap(HaylenHandle map, HaylenHandle other, float weight) override {
        calls.emplace_back("addMap");
        if (answers.addMap) {
            answers.addMap(map, other, weight);
        }
    }

    void fill(HaylenHandle map, float value) override {
        calls.emplace_back("fill");
        if (answers.fill) {
            answers.fill(map, value);
        }
    }

    [[nodiscard]] haylen::ai::InfluenceMapsClient::Spot findHighest(HaylenHandle map, haylen::math::Vec2 center, float radius) override {
        calls.emplace_back("findHighest");
        if (answers.findHighest) {
            return answers.findHighest(map, center, radius);
        }
        return {};
    }

    [[nodiscard]] haylen::ai::InfluenceMapsClient::Spot findLowest(HaylenHandle map, haylen::math::Vec2 center, float radius) override {
        calls.emplace_back("findLowest");
        if (answers.findLowest) {
            return answers.findLowest(map, center, radius);
        }
        return {};
    }
};

} // namespace haylen::test
