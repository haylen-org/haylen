// The command "haylen engine contract" generates this file from `engine/contract/spatial3d.json`, and the digest of the rest of the file is `32d0c2230ad83961a766af0eaec5db293a52c6a5d8f6528f36ce6580ddeebfd4`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/spatial/Indexes3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.spatial3d.Indexes3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeSpatial3DIndexes3D final : public haylen::spatial3d::Indexes3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::spatial3d::Indexes3DClient::Options& options)> create;
        std::function<void(HaylenHandle index)> release;
        std::function<void(HaylenHandle index, std::uint64_t id, haylen::math::Box3D bounds)> set;
        std::function<void(HaylenHandle index, std::span<const uint64_t> ids, std::span<const HaylenBox3D> bounds)> setAll;
        std::function<void(HaylenHandle index, std::uint64_t id, haylen::math::Vec3 center, float radius)> setSphere;
        std::function<bool(HaylenHandle index, std::uint64_t id)> removeEntry;
        std::function<void(HaylenHandle index)> clear;
        std::function<void(HaylenHandle index)> build;
        std::function<std::uint64_t(HaylenHandle index)> getCount;
        std::function<void(HaylenHandle index, haylen::math::Box3D area, HaylenSink entries)> query;
        std::function<void(HaylenHandle index, haylen::math::Vec3 center, float radius, HaylenSink entries)> querySphere;
        std::function<void(HaylenHandle index, haylen::math::Vec3 point, HaylenSink entries)> queryPoint;
        std::function<void(HaylenHandle index, const haylen::math::Mat4& viewProjection, haylen::spatial3d::Indexes3DClient::DepthRange depthRange, HaylenSink entries)> queryFrustum;
        std::function<void(HaylenHandle index, haylen::math::Vec3 from, haylen::math::Vec3 to, std::uint32_t limit, HaylenSink hits)> raycast;
        std::function<void(HaylenHandle index, haylen::math::Vec3 point, std::uint32_t count, float maxDistance, HaylenSink neighbors)> nearest;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::spatial3d::Indexes3DClient::Options& options) override {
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

    void set(HaylenHandle index, std::uint64_t id, haylen::math::Box3D bounds) override {
        calls.emplace_back("set");
        if (answers.set) {
            answers.set(index, id, bounds);
        }
    }

    void setAll(HaylenHandle index, std::span<const uint64_t> ids, std::span<const HaylenBox3D> bounds) override {
        calls.emplace_back("setAll");
        if (answers.setAll) {
            answers.setAll(index, ids, bounds);
        }
    }

    void setSphere(HaylenHandle index, std::uint64_t id, haylen::math::Vec3 center, float radius) override {
        calls.emplace_back("setSphere");
        if (answers.setSphere) {
            answers.setSphere(index, id, center, radius);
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

    void query(HaylenHandle index, haylen::math::Box3D area, HaylenSink entries) override {
        calls.emplace_back("query");
        if (answers.query) {
            answers.query(index, area, entries);
        }
    }

    void querySphere(HaylenHandle index, haylen::math::Vec3 center, float radius, HaylenSink entries) override {
        calls.emplace_back("querySphere");
        if (answers.querySphere) {
            answers.querySphere(index, center, radius, entries);
        }
    }

    void queryPoint(HaylenHandle index, haylen::math::Vec3 point, HaylenSink entries) override {
        calls.emplace_back("queryPoint");
        if (answers.queryPoint) {
            answers.queryPoint(index, point, entries);
        }
    }

    void queryFrustum(HaylenHandle index, const haylen::math::Mat4& viewProjection, haylen::spatial3d::Indexes3DClient::DepthRange depthRange, HaylenSink entries) override {
        calls.emplace_back("queryFrustum");
        if (answers.queryFrustum) {
            answers.queryFrustum(index, viewProjection, depthRange, entries);
        }
    }

    void raycast(HaylenHandle index, haylen::math::Vec3 from, haylen::math::Vec3 to, std::uint32_t limit, HaylenSink hits) override {
        calls.emplace_back("raycast");
        if (answers.raycast) {
            answers.raycast(index, from, to, limit, hits);
        }
    }

    void nearest(HaylenHandle index, haylen::math::Vec3 point, std::uint32_t count, float maxDistance, HaylenSink neighbors) override {
        calls.emplace_back("nearest");
        if (answers.nearest) {
            answers.nearest(index, point, count, maxDistance, neighbors);
        }
    }
};

} // namespace haylen::test
