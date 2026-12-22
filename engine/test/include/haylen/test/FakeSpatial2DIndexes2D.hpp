// The command "haylen engine contract" generates this file from `engine/contract/spatial2d.json`, and the digest of the rest of the file is `350e1e1fc034dab89e9ade3f8dfeb1a4cdfa7d3fc487549b0398cf83a4af3002`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/spatial/Indexes2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.spatial2d.Indexes2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeSpatial2DIndexes2D final : public haylen::spatial2d::Indexes2DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::spatial2d::Indexes2DClient::Options& options)> create;
        std::function<void(HaylenHandle index)> release;
        std::function<void(HaylenHandle index, std::uint64_t id, haylen::math::Rect2D bounds)> set;
        std::function<void(HaylenHandle index, std::span<const uint64_t> ids, std::span<const HaylenRect> bounds)> setAll;
        std::function<void(HaylenHandle index, std::uint64_t id, haylen::math::Vec2 center, float radius)> setCircle;
        std::function<bool(HaylenHandle index, std::uint64_t id)> removeEntry;
        std::function<void(HaylenHandle index)> clear;
        std::function<void(HaylenHandle index)> build;
        std::function<std::uint64_t(HaylenHandle index)> getCount;
        std::function<void(HaylenHandle index, haylen::math::Rect2D area, HaylenSink entries)> query;
        std::function<void(HaylenHandle index, haylen::math::Vec2 center, float radius, HaylenSink entries)> queryCircle;
        std::function<void(HaylenHandle index, haylen::math::Vec2 point, HaylenSink entries)> queryPoint;
        std::function<void(HaylenHandle index, haylen::math::Vec2 from, haylen::math::Vec2 to, std::uint32_t limit, HaylenSink hits)> raycast;
        std::function<void(HaylenHandle index, haylen::math::Vec2 point, std::uint32_t count, float maxDistance, HaylenSink neighbors)> nearest;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::spatial2d::Indexes2DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void release(HaylenHandle index) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(index);
        }
    }

    void set(HaylenHandle index, std::uint64_t id, haylen::math::Rect2D bounds) override {
        calls.emplace_back("set");
        if (answers.set) {
            answers.set(index, id, bounds);
        }
    }

    void setAll(HaylenHandle index, std::span<const uint64_t> ids, std::span<const HaylenRect> bounds) override {
        calls.emplace_back("setAll");
        if (answers.setAll) {
            answers.setAll(index, ids, bounds);
        }
    }

    void setCircle(HaylenHandle index, std::uint64_t id, haylen::math::Vec2 center, float radius) override {
        calls.emplace_back("setCircle");
        if (answers.setCircle) {
            answers.setCircle(index, id, center, radius);
        }
    }

    [[nodiscard]] bool removeEntry(HaylenHandle index, std::uint64_t id) override {
        calls.emplace_back("removeEntry");
        if (answers.removeEntry) {
            return answers.removeEntry(index, id);
        }
        return {};
    }

    void clear(HaylenHandle index) override {
        calls.emplace_back("clear");
        if (answers.clear) {
            answers.clear(index);
        }
    }

    void build(HaylenHandle index) override {
        calls.emplace_back("build");
        if (answers.build) {
            answers.build(index);
        }
    }

    [[nodiscard]] std::uint64_t getCount(HaylenHandle index) override {
        calls.emplace_back("getCount");
        if (answers.getCount) {
            return answers.getCount(index);
        }
        return {};
    }

    void query(HaylenHandle index, haylen::math::Rect2D area, HaylenSink entries) override {
        calls.emplace_back("query");
        if (answers.query) {
            answers.query(index, area, entries);
        }
    }

    void queryCircle(HaylenHandle index, haylen::math::Vec2 center, float radius, HaylenSink entries) override {
        calls.emplace_back("queryCircle");
        if (answers.queryCircle) {
            answers.queryCircle(index, center, radius, entries);
        }
    }

    void queryPoint(HaylenHandle index, haylen::math::Vec2 point, HaylenSink entries) override {
        calls.emplace_back("queryPoint");
        if (answers.queryPoint) {
            answers.queryPoint(index, point, entries);
        }
    }

    void raycast(HaylenHandle index, haylen::math::Vec2 from, haylen::math::Vec2 to, std::uint32_t limit, HaylenSink hits) override {
        calls.emplace_back("raycast");
        if (answers.raycast) {
            answers.raycast(index, from, to, limit, hits);
        }
    }

    void nearest(HaylenHandle index, haylen::math::Vec2 point, std::uint32_t count, float maxDistance, HaylenSink neighbors) override {
        calls.emplace_back("nearest");
        if (answers.nearest) {
            answers.nearest(index, point, count, maxDistance, neighbors);
        }
    }
};

} // namespace haylen::test
