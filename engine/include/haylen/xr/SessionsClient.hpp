// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `b55aeac4833aa3b6c7d34c0be9c79b4a871b09725d3bf942cfa205f3122aa087`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenXr.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"

namespace haylen::xr {

// The client of the service `haylen.xr.Sessions`, which calls the table of its provider. The sessions of XR of the app for plugins, which ask whether a runtime runs a mode, open a session, read in every frame where the person and the spaces are and what the session tracks, and end the session. The bus tells of every change of the state of a session as `XrSessionStateChanged`, and an extension that the plugin adds to `Extensions` receives the session itself, to add layers and anchors and to publish what it tracks.
class SessionsClient final {
  public:
    // How a request for a session ended.
    enum class Outcome : std::uint32_t {
        Opened,
        Denied,
        Unsupported,
        Failed,
    };

    // The session to open.
    struct Options {
        RuntimeClient::Mode mode{};
        bool hasSpace{};
        SessionClient::Space space{};
        std::span<const HaylenString> required{};
        std::span<const HaylenString> optional{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionsOptions toC(const Options& value) noexcept {
            HaylenXrSessionsOptions result{};
            result.header.type = HAYLEN_XR_SESSIONS_OPTIONS_TYPE;
            result.header.next = value.next;
            result.mode = static_cast<std::uint32_t>(value.mode);
            result.hasSpace = value.hasSpace;
            result.space = static_cast<std::uint32_t>(value.space);
            result.required = value.required.data();
            result.requiredCount = value.required.size();
            result.optional = value.optional.data();
            result.optionalCount = value.optional.size();
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenXrSessionsOptions& value) noexcept {
            Options result;
            result.mode = static_cast<RuntimeClient::Mode>(value.mode);
            result.hasSpace = value.hasSpace;
            result.space = static_cast<SessionClient::Space>(value.space);
            result.required = value.requiredCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.required, value.requiredCount);
            result.optional = value.optionalCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.optional, value.optionalCount);
            result.next = value.header.next;
            return result;
        }
    };

    // The answer of a request for a session, which stays valid while the callback runs.
    struct Opened {
        SessionsClient::Outcome outcome{};
        HaylenHandle session{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionsOpened toC(const Opened& value) noexcept {
            HaylenXrSessionsOpened result{};
            result.header.type = HAYLEN_XR_SESSIONS_OPENED_TYPE;
            result.header.next = value.next;
            result.outcome = static_cast<std::uint32_t>(value.outcome);
            result.session = value.session;
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Opened fromC(const HaylenXrSessionsOpened& value) noexcept {
            Opened result;
            result.outcome = static_cast<SessionsClient::Outcome>(value.outcome);
            result.session = value.session;
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // A session that the app or a plugin opened, whose text stays valid until the next call.
    struct Info {
        HaylenHandle session{};
        RuntimeClient::Mode mode{};
        SessionClient::Space space{};
        SessionClient::State state{};
        std::string_view runtime{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionsInfo toC(const Info& value) noexcept {
            HaylenXrSessionsInfo result{};
            result.header.type = HAYLEN_XR_SESSIONS_INFO_TYPE;
            result.header.next = value.next;
            result.session = value.session;
            result.mode = static_cast<std::uint32_t>(value.mode);
            result.space = static_cast<std::uint32_t>(value.space);
            result.state = static_cast<std::uint32_t>(value.state);
            result.runtime = haylen::core::ContractValues::toC(value.runtime);
            return result;
        }
        [[nodiscard]] static Info fromC(const HaylenXrSessionsInfo& value) noexcept {
            Info result;
            result.session = value.session;
            result.mode = static_cast<RuntimeClient::Mode>(value.mode);
            result.space = static_cast<SessionClient::Space>(value.space);
            result.state = static_cast<SessionClient::State>(value.state);
            result.runtime = haylen::core::ContractValues::fromC(value.runtime);
            result.next = value.header.next;
            return result;
        }
    };

    // A hand of the person in the frame that the app updates.
    struct Hand {
        SessionClient::Handedness handedness{};
        bool tracked{};
        float pinch{};
        SessionClient::Location aim{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionsHand toC(const Hand& value) noexcept {
            HaylenXrSessionsHand result{};
            result.header.type = HAYLEN_XR_SESSIONS_HAND_TYPE;
            result.header.next = value.next;
            result.handedness = static_cast<std::uint32_t>(value.handedness);
            result.tracked = value.tracked;
            result.pinch = value.pinch;
            result.aim = SessionClient::Location::toC(value.aim);
            return result;
        }
        [[nodiscard]] static Hand fromC(const HaylenXrSessionsHand& value) noexcept {
            Hand result;
            result.handedness = static_cast<SessionClient::Handedness>(value.handedness);
            result.tracked = value.tracked;
            result.pinch = value.pinch;
            result.aim = SessionClient::Location::fromC(value.aim);
            result.next = value.header.next;
            return result;
        }
    };

    // Both hands of the person.
    struct Hands {
        SessionsClient::Hand left{};
        SessionsClient::Hand right{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionsHands toC(const Hands& value) noexcept {
            HaylenXrSessionsHands result{};
            result.header.type = HAYLEN_XR_SESSIONS_HANDS_TYPE;
            result.header.next = value.next;
            result.left = SessionsClient::Hand::toC(value.left);
            result.right = SessionsClient::Hand::toC(value.right);
            return result;
        }
        [[nodiscard]] static Hands fromC(const HaylenXrSessionsHands& value) noexcept {
            Hands result;
            result.left = SessionsClient::Hand::fromC(value.left);
            result.right = SessionsClient::Hand::fromC(value.right);
            result.next = value.header.next;
            return result;
        }
    };

    // The body of the person in the frame that the app updates.
    struct Body {
        bool tracked{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionsBody toC(const Body& value) noexcept {
            HaylenXrSessionsBody result{};
            result.header.type = HAYLEN_XR_SESSIONS_BODY_TYPE;
            result.header.next = value.next;
            result.tracked = value.tracked;
            return result;
        }
        [[nodiscard]] static Body fromC(const HaylenXrSessionsBody& value) noexcept {
            Body result;
            result.tracked = value.tracked;
            result.next = value.header.next;
            return result;
        }
    };

    // The face of the person in the frame that the app updates.
    struct Face {
        bool tracked{};
        TrackingClient::Face face{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionsFace toC(const Face& value) noexcept {
            HaylenXrSessionsFace result{};
            result.header.type = HAYLEN_XR_SESSIONS_FACE_TYPE;
            result.header.next = value.next;
            result.tracked = value.tracked;
            result.face = TrackingClient::Face::toC(value.face);
            return result;
        }
        [[nodiscard]] static Face fromC(const HaylenXrSessionsFace& value) noexcept {
            Face result;
            result.tracked = value.tracked;
            result.face = TrackingClient::Face::fromC(value.face);
            result.next = value.header.next;
            return result;
        }
    };

    // A flat surface of the world, such as the floor, a wall or a table, whose text and outline stay valid while the sink receives it.
    struct Plane {
        TrackingClient::Plane plane{};
        std::span<const HaylenVec2> polygon{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionsPlane toC(const Plane& value) noexcept {
            HaylenXrSessionsPlane result{};
            result.header.type = HAYLEN_XR_SESSIONS_PLANE_TYPE;
            result.header.next = value.next;
            result.plane = TrackingClient::Plane::toC(value.plane);
            result.polygon = value.polygon.data();
            result.polygonCount = value.polygon.size();
            return result;
        }
        [[nodiscard]] static Plane fromC(const HaylenXrSessionsPlane& value) noexcept {
            Plane result;
            result.plane = TrackingClient::Plane::fromC(value.plane);
            result.polygon = value.polygonCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.polygon, value.polygonCount);
            result.next = value.header.next;
            return result;
        }
    };

    // A mesh of the surfaces of the world, such as a room with its furniture, whose text stays valid while the sink receives it.
    struct SceneMesh {
        TrackingClient::SceneMesh mesh{};
        std::uint64_t revision{};
        std::uint32_t vertexCount{};
        std::uint32_t indexCount{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionsSceneMesh toC(const SceneMesh& value) noexcept {
            HaylenXrSessionsSceneMesh result{};
            result.header.type = HAYLEN_XR_SESSIONS_SCENE_MESH_TYPE;
            result.header.next = value.next;
            result.mesh = TrackingClient::SceneMesh::toC(value.mesh);
            result.revision = value.revision;
            result.vertexCount = value.vertexCount;
            result.indexCount = value.indexCount;
            return result;
        }
        [[nodiscard]] static SceneMesh fromC(const HaylenXrSessionsSceneMesh& value) noexcept {
            SceneMesh result;
            result.mesh = TrackingClient::SceneMesh::fromC(value.mesh);
            result.revision = value.revision;
            result.vertexCount = value.vertexCount;
            result.indexCount = value.indexCount;
            result.next = value.header.next;
            return result;
        }
    };

    // A place that stays fixed to the world, whose texts stay valid while the sink receives it.
    struct Anchor {
        TrackingClient::Anchor anchor{};
        bool addedByApp{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionsAnchor toC(const Anchor& value) noexcept {
            HaylenXrSessionsAnchor result{};
            result.header.type = HAYLEN_XR_SESSIONS_ANCHOR_TYPE;
            result.header.next = value.next;
            result.anchor = TrackingClient::Anchor::toC(value.anchor);
            result.addedByApp = value.addedByApp;
            return result;
        }
        [[nodiscard]] static Anchor fromC(const HaylenXrSessionsAnchor& value) noexcept {
            Anchor result;
            result.anchor = TrackingClient::Anchor::fromC(value.anchor);
            result.addedByApp = value.addedByApp;
            result.next = value.header.next;
            return result;
        }
    };

    // A source of input, such as a controller, a hand, the gaze or a finger on a screen, whose text stays valid while the sink receives it.
    struct Input {
        SessionClient::InputSource source{};
        std::string_view profile{};
        std::uint64_t device{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionsInput toC(const Input& value) noexcept {
            HaylenXrSessionsInput result{};
            result.header.type = HAYLEN_XR_SESSIONS_INPUT_TYPE;
            result.header.next = value.next;
            result.source = SessionClient::InputSource::toC(value.source);
            result.profile = haylen::core::ContractValues::toC(value.profile);
            result.device = value.device;
            return result;
        }
        [[nodiscard]] static Input fromC(const HaylenXrSessionsInput& value) noexcept {
            Input result;
            result.source = SessionClient::InputSource::fromC(value.source);
            result.profile = haylen::core::ContractValues::fromC(value.profile);
            result.device = value.device;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.xr.Sessions";

    SessionsClient() = default;
    explicit SessionsClient(HaylenObject object) noexcept : table(static_cast<const HaylenXrSessionsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void getSupport(RuntimeClient::Mode mode, HaylenOwner owner, HaylenCallback answered) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getSupport(self, static_cast<std::uint32_t>(mode), owner, answered, failure.getError());
        failure.check(code, kName, "getSupport");
    }

    void open(const SessionsClient::Options& options, HaylenOwner owner, HaylenCallback opened) const {
        const HaylenXrSessionsOptions optionsValue = SessionsClient::Options::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, &optionsValue, owner, opened, failure.getError());
        failure.check(code, kName, "open");
    }

    void list(HaylenSink sessions) const noexcept {
        table->list(self, sessions);
    }

    [[nodiscard]] SessionsClient::Info getInfo(HaylenHandle session) const {
        HaylenXrSessionsInfo result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInfo(self, session, &result, failure.getError());
        failure.check(code, kName, "getInfo");
        return SessionsClient::Info::fromC(result);
    }

    [[nodiscard]] SessionClient::Frame getFrame(HaylenHandle session) const {
        HaylenXrSessionFrame result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getFrame(self, session, &result, failure.getError());
        failure.check(code, kName, "getFrame");
        return SessionClient::Frame::fromC(result);
    }

    [[nodiscard]] SessionClient::View getView(HaylenHandle session, std::uint32_t index) const {
        HaylenXrSessionView result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getView(self, session, index, &result, failure.getError());
        failure.check(code, kName, "getView");
        return SessionClient::View::fromC(result);
    }

    [[nodiscard]] SessionClient::Location locate(HaylenHandle session, SessionClient::Space space) const {
        HaylenXrSessionLocation result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->locate(self, session, static_cast<std::uint32_t>(space), &result, failure.getError());
        failure.check(code, kName, "locate");
        return SessionClient::Location::fromC(result);
    }

    void listInputs(HaylenHandle session, HaylenSink inputs) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listInputs(self, session, inputs, failure.getError());
        failure.check(code, kName, "listInputs");
    }

    [[nodiscard]] std::uint32_t readBounds(HaylenHandle session, varn_dataview* points) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readBounds(self, session, points, &result, failure.getError());
        failure.check(code, kName, "readBounds");
        return result;
    }

    [[nodiscard]] SessionsClient::Hands readHands(HaylenHandle session, varn_dataview* joints) const {
        HaylenXrSessionsHands result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readHands(self, session, joints, &result, failure.getError());
        failure.check(code, kName, "readHands");
        return SessionsClient::Hands::fromC(result);
    }

    [[nodiscard]] SessionsClient::Body readBody(HaylenHandle session, varn_dataview* joints) const {
        HaylenXrSessionsBody result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readBody(self, session, joints, &result, failure.getError());
        failure.check(code, kName, "readBody");
        return SessionsClient::Body::fromC(result);
    }

    [[nodiscard]] SessionsClient::Face readFace(HaylenHandle session, varn_dataview* expressions) const {
        HaylenXrSessionsFace result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readFace(self, session, expressions, &result, failure.getError());
        failure.check(code, kName, "readFace");
        return SessionsClient::Face::fromC(result);
    }

    void listPlanes(HaylenHandle session, HaylenSink planes) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listPlanes(self, session, planes, failure.getError());
        failure.check(code, kName, "listPlanes");
    }

    void listSceneMeshes(HaylenHandle session, HaylenSink meshes) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listSceneMeshes(self, session, meshes, failure.getError());
        failure.check(code, kName, "listSceneMeshes");
    }

    void readSceneMesh(HaylenHandle session, std::uint64_t mesh, varn_dataview* vertices, varn_dataview* indices) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readSceneMesh(self, session, mesh, vertices, indices, failure.getError());
        failure.check(code, kName, "readSceneMesh");
    }

    void listAnchors(HaylenHandle session, HaylenSink anchors) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listAnchors(self, session, anchors, failure.getError());
        failure.check(code, kName, "listAnchors");
    }

    void close(HaylenHandle session) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->close(self, session, failure.getError());
        failure.check(code, kName, "close");
    }

  private:
    const HaylenXrSessionsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::xr

namespace haylen::core {

template <> struct EnumNames<haylen::xr::SessionsClient::Outcome> : EnumTable<haylen::xr::SessionsClient::Outcome> {
    static constexpr std::array<Entry, 4> kNames{{{"opened", Value::Opened}, {"denied", Value::Denied}, {"unsupported", Value::Unsupported}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
