// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `1c7a90b56bee844215b5bfc7172418bcbbc14f60e94e07c76a4a6cadfafe43fd`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/navigation/NavMesh3DProvider.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace haylen::test {

// A fake of the interface `haylen.navigation3d.NavMesh3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNavigation3DNavMesh3D final : public haylen::navigation3d::NavMesh3DProvider {
  public:
    struct Answers {
        std::function<void(HaylenSink pieces)> encode;
        std::function<haylen::navigation3d::NavMesh3DClient::Facts()> getFacts;
        std::function<void(HaylenSink areas)> readAreas;
        std::function<haylen::navigation3d::NavMesh3DClient::Counts()> getCounts;
        std::function<haylen::navigation3d::NavMesh3DClient::Location(haylen::math::Vec3 point, const haylen::navigation3d::NavMesh3DClient::Query& query)> findNearest;
        std::function<haylen::navigation3d::NavMesh3DClient::PathFacts(haylen::math::Vec3 start, haylen::math::Vec3 goal, const haylen::navigation3d::NavMesh3DClient::Query& query, HaylenSink points)> findPath;
        std::function<haylen::navigation3d::NavMesh3DClient::Hit(haylen::math::Vec3 start, haylen::math::Vec3 end, const haylen::navigation3d::NavMesh3DClient::Query& query)> raycast;
        std::function<haylen::navigation3d::NavMesh3DClient::Location(haylen::math::Vec3 start, haylen::math::Vec3 end, const haylen::navigation3d::NavMesh3DClient::Query& query)> moveAlongSurface;
        std::function<haylen::navigation3d::NavMesh3DClient::WallHit(haylen::math::Vec3 point, float radius, const haylen::navigation3d::NavMesh3DClient::Query& query)> findDistanceToWall;
        std::function<haylen::navigation3d::NavMesh3DClient::Location(std::uint64_t seed, const haylen::navigation3d::NavMesh3DClient::Query& query)> findRandomPoint;
        std::function<haylen::navigation3d::NavMesh3DClient::Location(haylen::math::Vec3 center, float radius, std::uint64_t seed, const haylen::navigation3d::NavMesh3DClient::Query& query)> findRandomPointAround;
        std::function<std::uint32_t(const haylen::navigation3d::NavMesh3DClient::Obstacle& obstacle)> addObstacle;
        std::function<void(std::uint32_t id, const haylen::navigation3d::NavMesh3DClient::Obstacle& obstacle)> setObstacle;
        std::function<bool(std::uint32_t id)> removeObstacle;
        std::function<haylen::navigation3d::NavMesh3DClient::FoundObstacle(std::uint32_t id)> getObstacle;
        std::function<std::uint32_t(const haylen::navigation3d::Link3D& link)> addLink;
        std::function<bool(std::uint32_t id)> removeLink;
        std::function<haylen::navigation3d::NavMesh3DClient::FoundLink(std::uint32_t id)> getLink;
        std::function<void(const haylen::navigation3d::NavGeometry3D& geometry, haylen::math::Box3D area)> rebuild;
        std::function<void()> update;
        std::function<void(HaylenCallback done)> whenUpToDate;
        std::function<void(HaylenSink triangles)> readTriangles;
        std::function<void(haylen::debug::DebugDrawClient target)> drawDebug;
        std::function<haylen::navigation3d::Crowd3DClient(const haylen::navigation3d::Crowd3DClient::Options& options)> createCrowd;
        std::function<void()> release;
    };

    FakeNavigation3DNavMesh3D() : NavMesh3DProvider(this) {}

    Answers answers;
    std::vector<std::string_view> calls;

    void encode(HaylenSink pieces) override {
        calls.emplace_back("encode");
        if (answers.encode) {
            answers.encode(pieces);
            return;
        }
        haylen::navigation3d::NavMesh3DProvider::encode(pieces);
    }

    [[nodiscard]] haylen::navigation3d::NavMesh3DClient::Facts getFacts() noexcept override {
        calls.emplace_back("getFacts");
        if (answers.getFacts) {
            return answers.getFacts();
        }
        return {};
    }

    void readAreas(HaylenSink areas) noexcept override {
        calls.emplace_back("readAreas");
        if (answers.readAreas) {
            answers.readAreas(areas);
        }
    }

    [[nodiscard]] haylen::navigation3d::NavMesh3DClient::Counts getCounts() noexcept override {
        calls.emplace_back("getCounts");
        if (answers.getCounts) {
            return answers.getCounts();
        }
        return {};
    }

    [[nodiscard]] haylen::navigation3d::NavMesh3DClient::Location findNearest(haylen::math::Vec3 point, const haylen::navigation3d::NavMesh3DClient::Query& query) override {
        calls.emplace_back("findNearest");
        if (answers.findNearest) {
            return answers.findNearest(point, query);
        }
        return {};
    }

    [[nodiscard]] haylen::navigation3d::NavMesh3DClient::PathFacts findPath(haylen::math::Vec3 start, haylen::math::Vec3 goal, const haylen::navigation3d::NavMesh3DClient::Query& query, HaylenSink points) override {
        calls.emplace_back("findPath");
        if (answers.findPath) {
            return answers.findPath(start, goal, query, points);
        }
        return {};
    }

    [[nodiscard]] haylen::navigation3d::NavMesh3DClient::Hit raycast(haylen::math::Vec3 start, haylen::math::Vec3 end, const haylen::navigation3d::NavMesh3DClient::Query& query) override {
        calls.emplace_back("raycast");
        if (answers.raycast) {
            return answers.raycast(start, end, query);
        }
        return haylen::navigation3d::NavMesh3DProvider::raycast(start, end, query);
    }

    [[nodiscard]] haylen::navigation3d::NavMesh3DClient::Location moveAlongSurface(haylen::math::Vec3 start, haylen::math::Vec3 end, const haylen::navigation3d::NavMesh3DClient::Query& query) override {
        calls.emplace_back("moveAlongSurface");
        if (answers.moveAlongSurface) {
            return answers.moveAlongSurface(start, end, query);
        }
        return haylen::navigation3d::NavMesh3DProvider::moveAlongSurface(start, end, query);
    }

    [[nodiscard]] haylen::navigation3d::NavMesh3DClient::WallHit findDistanceToWall(haylen::math::Vec3 point, float radius, const haylen::navigation3d::NavMesh3DClient::Query& query) override {
        calls.emplace_back("findDistanceToWall");
        if (answers.findDistanceToWall) {
            return answers.findDistanceToWall(point, radius, query);
        }
        return haylen::navigation3d::NavMesh3DProvider::findDistanceToWall(point, radius, query);
    }

    [[nodiscard]] haylen::navigation3d::NavMesh3DClient::Location findRandomPoint(std::uint64_t seed, const haylen::navigation3d::NavMesh3DClient::Query& query) override {
        calls.emplace_back("findRandomPoint");
        if (answers.findRandomPoint) {
            return answers.findRandomPoint(seed, query);
        }
        return haylen::navigation3d::NavMesh3DProvider::findRandomPoint(seed, query);
    }

    [[nodiscard]] haylen::navigation3d::NavMesh3DClient::Location findRandomPointAround(haylen::math::Vec3 center, float radius, std::uint64_t seed, const haylen::navigation3d::NavMesh3DClient::Query& query) override {
        calls.emplace_back("findRandomPointAround");
        if (answers.findRandomPointAround) {
            return answers.findRandomPointAround(center, radius, seed, query);
        }
        return haylen::navigation3d::NavMesh3DProvider::findRandomPointAround(center, radius, seed, query);
    }

    [[nodiscard]] std::uint32_t addObstacle(const haylen::navigation3d::NavMesh3DClient::Obstacle& obstacle) override {
        calls.emplace_back("addObstacle");
        if (answers.addObstacle) {
            return answers.addObstacle(obstacle);
        }
        return haylen::navigation3d::NavMesh3DProvider::addObstacle(obstacle);
    }

    void setObstacle(std::uint32_t id, const haylen::navigation3d::NavMesh3DClient::Obstacle& obstacle) override {
        calls.emplace_back("setObstacle");
        if (answers.setObstacle) {
            answers.setObstacle(id, obstacle);
            return;
        }
        haylen::navigation3d::NavMesh3DProvider::setObstacle(id, obstacle);
    }

    [[nodiscard]] bool removeObstacle(std::uint32_t id) override {
        calls.emplace_back("removeObstacle");
        if (answers.removeObstacle) {
            return answers.removeObstacle(id);
        }
        return haylen::navigation3d::NavMesh3DProvider::removeObstacle(id);
    }

    [[nodiscard]] haylen::navigation3d::NavMesh3DClient::FoundObstacle getObstacle(std::uint32_t id) override {
        calls.emplace_back("getObstacle");
        if (answers.getObstacle) {
            return answers.getObstacle(id);
        }
        return haylen::navigation3d::NavMesh3DProvider::getObstacle(id);
    }

    [[nodiscard]] std::uint32_t addLink(const haylen::navigation3d::Link3D& link) override {
        calls.emplace_back("addLink");
        if (answers.addLink) {
            return answers.addLink(link);
        }
        return haylen::navigation3d::NavMesh3DProvider::addLink(link);
    }

    [[nodiscard]] bool removeLink(std::uint32_t id) override {
        calls.emplace_back("removeLink");
        if (answers.removeLink) {
            return answers.removeLink(id);
        }
        return haylen::navigation3d::NavMesh3DProvider::removeLink(id);
    }

    [[nodiscard]] haylen::navigation3d::NavMesh3DClient::FoundLink getLink(std::uint32_t id) override {
        calls.emplace_back("getLink");
        if (answers.getLink) {
            return answers.getLink(id);
        }
        return haylen::navigation3d::NavMesh3DProvider::getLink(id);
    }

    void rebuild(const haylen::navigation3d::NavGeometry3D& geometry, haylen::math::Box3D area) override {
        calls.emplace_back("rebuild");
        if (answers.rebuild) {
            answers.rebuild(geometry, area);
            return;
        }
        haylen::navigation3d::NavMesh3DProvider::rebuild(geometry, area);
    }

    void update() override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update();
            return;
        }
        haylen::navigation3d::NavMesh3DProvider::update();
    }

    void whenUpToDate(HaylenCallback done) noexcept override {
        calls.emplace_back("whenUpToDate");
        if (answers.whenUpToDate) {
            answers.whenUpToDate(done);
            return;
        }
        haylen::navigation3d::NavMesh3DProvider::whenUpToDate(done);
    }

    void readTriangles(HaylenSink triangles) override {
        calls.emplace_back("readTriangles");
        if (answers.readTriangles) {
            answers.readTriangles(triangles);
            return;
        }
        haylen::navigation3d::NavMesh3DProvider::readTriangles(triangles);
    }

    void drawDebug(haylen::debug::DebugDrawClient target) override {
        calls.emplace_back("drawDebug");
        if (answers.drawDebug) {
            answers.drawDebug(target);
            return;
        }
        haylen::navigation3d::NavMesh3DProvider::drawDebug(target);
    }

    [[nodiscard]] haylen::navigation3d::Crowd3DClient createCrowd(const haylen::navigation3d::Crowd3DClient::Options& options) override {
        calls.emplace_back("createCrowd");
        if (answers.createCrowd) {
            return answers.createCrowd(options);
        }
        return haylen::navigation3d::NavMesh3DProvider::createCrowd(options);
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
