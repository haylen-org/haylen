// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `d2b7118615c48c2be3b85c73afdc55bcd91a0344f2c120065d08554c57f71f69`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/xr/SessionsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.xr.Sessions`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeXrSessions final : public haylen::xr::SessionsProvider {
  public:
    struct Answers {
        std::function<void(haylen::xr::RuntimeClient::Mode mode, HaylenOwner owner, HaylenCallback answered)> getSupport;
        std::function<void(const haylen::xr::SessionsClient::Options& options, HaylenOwner owner, HaylenCallback opened)> open;
        std::function<void(HaylenSink sessions)> list;
        std::function<haylen::xr::SessionsClient::Info(HaylenHandle session)> getInfo;
        std::function<haylen::xr::SessionClient::Frame(HaylenHandle session)> getFrame;
        std::function<haylen::xr::SessionClient::View(HaylenHandle session, std::uint32_t index)> getView;
        std::function<haylen::xr::SessionClient::Location(HaylenHandle session, haylen::xr::SessionClient::Space space)> locate;
        std::function<void(HaylenHandle session, HaylenSink inputs)> listInputs;
        std::function<std::uint32_t(HaylenHandle session, varn_dataview* points)> readBounds;
        std::function<haylen::xr::SessionsClient::Hands(HaylenHandle session, varn_dataview* joints)> readHands;
        std::function<haylen::xr::SessionsClient::Body(HaylenHandle session, varn_dataview* joints)> readBody;
        std::function<haylen::xr::SessionsClient::Face(HaylenHandle session, varn_dataview* expressions)> readFace;
        std::function<void(HaylenHandle session, HaylenSink planes)> listPlanes;
        std::function<void(HaylenHandle session, HaylenSink meshes)> listSceneMeshes;
        std::function<void(HaylenHandle session, std::uint64_t mesh, varn_dataview* vertices, varn_dataview* indices)> readSceneMesh;
        std::function<void(HaylenHandle session, HaylenSink anchors)> listAnchors;
        std::function<std::uint64_t(HaylenHandle session, const haylen::xr::SessionClient::Pose& pose, HaylenOwner owner)> addAnchor;
        std::function<void(HaylenHandle session, std::uint64_t anchor)> removeAnchor;
        std::function<HaylenHandle(HaylenHandle session, const haylen::xr::SessionClient::HitTest& test, HaylenOwner owner)> addHitTest;
        std::function<void(HaylenHandle test, HaylenSink hits)> readHits;
        std::function<void(HaylenHandle test)> removeHitTest;
        std::function<void(HaylenHandle session, HaylenSink cameras)> listCameras;
        std::function<HaylenHandle(HaylenHandle session, std::uint32_t view, HaylenOwner owner)> getCameraTexture;
        std::function<haylen::xr::SessionsClient::Light(HaylenHandle session)> getLight;
        std::function<void(HaylenHandle session, HaylenSink depths)> listDepths;
        std::function<void(HaylenHandle session, std::uint32_t view, varn_dataview* meters)> readDepth;
        std::function<float(HaylenHandle session, std::uint32_t view, haylen::math::Vec2 point)> getDistance;
        std::function<void(HaylenHandle session, std::span<const HaylenString> extensions)> requestModels;
        std::function<void(HaylenHandle session, HaylenSink models)> listModels;
        std::function<void(HaylenHandle session, std::uint64_t model, HaylenSink nodes)> listModelNodes;
        std::function<std::span<const std::byte>(HaylenHandle session, std::uint64_t model)> getModelData;
        std::function<void(HaylenHandle session)> close;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void getSupport(haylen::xr::RuntimeClient::Mode mode, HaylenOwner owner, HaylenCallback answered) override {
        calls.emplace_back("getSupport");
        if (answers.getSupport) {
            answers.getSupport(mode, owner, answered);
            return;
        }
        haylen::core::ContractCallback(answered).release();
    }

    void open(const haylen::xr::SessionsClient::Options& options, HaylenOwner owner, HaylenCallback opened) override {
        calls.emplace_back("open");
        if (answers.open) {
            answers.open(options, owner, opened);
            return;
        }
        haylen::core::ContractCallback(opened).release();
    }

    void list(HaylenSink sessions) noexcept override {
        calls.emplace_back("list");
        if (answers.list) {
            answers.list(sessions);
        }
    }

    [[nodiscard]] haylen::xr::SessionsClient::Info getInfo(HaylenHandle session) override {
        calls.emplace_back("getInfo");
        if (answers.getInfo) {
            return answers.getInfo(session);
        }
        return {};
    }

    [[nodiscard]] haylen::xr::SessionClient::Frame getFrame(HaylenHandle session) override {
        calls.emplace_back("getFrame");
        if (answers.getFrame) {
            return answers.getFrame(session);
        }
        return {};
    }

    [[nodiscard]] haylen::xr::SessionClient::View getView(HaylenHandle session, std::uint32_t index) override {
        calls.emplace_back("getView");
        if (answers.getView) {
            return answers.getView(session, index);
        }
        return {};
    }

    [[nodiscard]] haylen::xr::SessionClient::Location locate(HaylenHandle session, haylen::xr::SessionClient::Space space) override {
        calls.emplace_back("locate");
        if (answers.locate) {
            return answers.locate(session, space);
        }
        return {};
    }

    void listInputs(HaylenHandle session, HaylenSink inputs) override {
        calls.emplace_back("listInputs");
        if (answers.listInputs) {
            answers.listInputs(session, inputs);
        }
    }

    [[nodiscard]] std::uint32_t readBounds(HaylenHandle session, varn_dataview* points) override {
        calls.emplace_back("readBounds");
        if (answers.readBounds) {
            return answers.readBounds(session, points);
        }
        return {};
    }

    [[nodiscard]] haylen::xr::SessionsClient::Hands readHands(HaylenHandle session, varn_dataview* joints) override {
        calls.emplace_back("readHands");
        if (answers.readHands) {
            return answers.readHands(session, joints);
        }
        return {};
    }

    [[nodiscard]] haylen::xr::SessionsClient::Body readBody(HaylenHandle session, varn_dataview* joints) override {
        calls.emplace_back("readBody");
        if (answers.readBody) {
            return answers.readBody(session, joints);
        }
        return {};
    }

    [[nodiscard]] haylen::xr::SessionsClient::Face readFace(HaylenHandle session, varn_dataview* expressions) override {
        calls.emplace_back("readFace");
        if (answers.readFace) {
            return answers.readFace(session, expressions);
        }
        return {};
    }

    void listPlanes(HaylenHandle session, HaylenSink planes) override {
        calls.emplace_back("listPlanes");
        if (answers.listPlanes) {
            answers.listPlanes(session, planes);
        }
    }

    void listSceneMeshes(HaylenHandle session, HaylenSink meshes) override {
        calls.emplace_back("listSceneMeshes");
        if (answers.listSceneMeshes) {
            answers.listSceneMeshes(session, meshes);
        }
    }

    void readSceneMesh(HaylenHandle session, std::uint64_t mesh, varn_dataview* vertices, varn_dataview* indices) override {
        calls.emplace_back("readSceneMesh");
        if (answers.readSceneMesh) {
            answers.readSceneMesh(session, mesh, vertices, indices);
        }
    }

    void listAnchors(HaylenHandle session, HaylenSink anchors) override {
        calls.emplace_back("listAnchors");
        if (answers.listAnchors) {
            answers.listAnchors(session, anchors);
        }
    }

    [[nodiscard]] std::uint64_t addAnchor(HaylenHandle session, const haylen::xr::SessionClient::Pose& pose, HaylenOwner owner) override {
        calls.emplace_back("addAnchor");
        if (answers.addAnchor) {
            return answers.addAnchor(session, pose, owner);
        }
        return {};
    }

    void removeAnchor(HaylenHandle session, std::uint64_t anchor) override {
        calls.emplace_back("removeAnchor");
        if (answers.removeAnchor) {
            answers.removeAnchor(session, anchor);
        }
    }

    [[nodiscard]] HaylenHandle addHitTest(HaylenHandle session, const haylen::xr::SessionClient::HitTest& test, HaylenOwner owner) override {
        calls.emplace_back("addHitTest");
        if (answers.addHitTest) {
            return answers.addHitTest(session, test, owner);
        }
        return {};
    }

    void readHits(HaylenHandle test, HaylenSink hits) override {
        calls.emplace_back("readHits");
        if (answers.readHits) {
            answers.readHits(test, hits);
        }
    }

    void removeHitTest(HaylenHandle test) override {
        calls.emplace_back("removeHitTest");
        if (answers.removeHitTest) {
            answers.removeHitTest(test);
        }
    }

    void listCameras(HaylenHandle session, HaylenSink cameras) override {
        calls.emplace_back("listCameras");
        if (answers.listCameras) {
            answers.listCameras(session, cameras);
        }
    }

    [[nodiscard]] HaylenHandle getCameraTexture(HaylenHandle session, std::uint32_t view, HaylenOwner owner) override {
        calls.emplace_back("getCameraTexture");
        if (answers.getCameraTexture) {
            return answers.getCameraTexture(session, view, owner);
        }
        return {};
    }

    [[nodiscard]] haylen::xr::SessionsClient::Light getLight(HaylenHandle session) override {
        calls.emplace_back("getLight");
        if (answers.getLight) {
            return answers.getLight(session);
        }
        return {};
    }

    void listDepths(HaylenHandle session, HaylenSink depths) override {
        calls.emplace_back("listDepths");
        if (answers.listDepths) {
            answers.listDepths(session, depths);
        }
    }

    void readDepth(HaylenHandle session, std::uint32_t view, varn_dataview* meters) override {
        calls.emplace_back("readDepth");
        if (answers.readDepth) {
            answers.readDepth(session, view, meters);
        }
    }

    [[nodiscard]] float getDistance(HaylenHandle session, std::uint32_t view, haylen::math::Vec2 point) override {
        calls.emplace_back("getDistance");
        if (answers.getDistance) {
            return answers.getDistance(session, view, point);
        }
        return {};
    }

    void requestModels(HaylenHandle session, std::span<const HaylenString> extensions) override {
        calls.emplace_back("requestModels");
        if (answers.requestModels) {
            answers.requestModels(session, extensions);
        }
    }

    void listModels(HaylenHandle session, HaylenSink models) override {
        calls.emplace_back("listModels");
        if (answers.listModels) {
            answers.listModels(session, models);
        }
    }

    void listModelNodes(HaylenHandle session, std::uint64_t model, HaylenSink nodes) override {
        calls.emplace_back("listModelNodes");
        if (answers.listModelNodes) {
            answers.listModelNodes(session, model, nodes);
        }
    }

    [[nodiscard]] std::span<const std::byte> getModelData(HaylenHandle session, std::uint64_t model) override {
        calls.emplace_back("getModelData");
        if (answers.getModelData) {
            return answers.getModelData(session, model);
        }
        return {};
    }

    void close(HaylenHandle session) override {
        calls.emplace_back("close");
        if (answers.close) {
            answers.close(session);
        }
    }
};

} // namespace haylen::test
