// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `54358b2836829a90a73247498245edc97c30bbff1bccade9b2c0c9096e5ba7f2`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenXr.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::xr {

// The client of the interface `haylen.xr.Session`, which calls the table of its provider. A session of XR that a runtime opened, which reports its states through the callback that `open` took, on the frame thread. While the session runs, the platform plays the frames of the engine at the pace of the runtime, and in every frame the engine reads the frame of the runtime with `beginFrame` before the app updates, the views of that frame with `getView` and the places of its spaces with `locate`, all at the moment that the frame shows, and hands the frame back with `endFrame` once it drew. The one who opened it lets it go once with `release`, which ends the session without reporting anything more, and no call reaches it after that.
class SessionClient final {
  public:
    // Where the session is in its life.
    enum class State : std::uint32_t {
        Idle,
        Ready,
        Running,
        Visible,
        Focused,
        Stopping,
        Lost,
        Ended,
    };

    // A space of reference in meters, whose origin and axes the runtime tracks.
    enum class Space : std::uint32_t {
        Local,
        LocalFloor,
        Stage,
        Unbounded,
        Viewer,
    };

    // What happened to the session.
    enum class EventKind : std::uint32_t {
        StateChanged,
        Denied,
        Unsupported,
        Failed,
    };

    // What happened to the session, which stays valid while the callback runs.
    struct Event {
        SessionClient::EventKind kind{};
        SessionClient::State state{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionEvent toC(const Event& value) noexcept {
            HaylenXrSessionEvent result{};
            result.header.type = HAYLEN_XR_SESSION_EVENT_TYPE;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.state = static_cast<std::uint32_t>(value.state);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenXrSessionEvent& value) noexcept {
            Event result;
            result.kind = static_cast<SessionClient::EventKind>(value.kind);
            result.state = static_cast<SessionClient::State>(value.state);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // A place and a turn in meters.
    struct Pose {
        haylen::math::Vec3 position{};
        haylen::math::Quat orientation{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionPose toC(const Pose& value) noexcept {
            HaylenXrSessionPose result{};
            result.header.type = HAYLEN_XR_SESSION_POSE_TYPE;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.orientation = haylen::core::ContractValues::toC(value.orientation);
            return result;
        }
        [[nodiscard]] static Pose fromC(const HaylenXrSessionPose& value) noexcept {
            Pose result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.orientation = haylen::core::ContractValues::fromC(value.orientation);
            result.next = value.header.next;
            return result;
        }
    };

    // The frame of the runtime that the frame of the engine draws.
    struct Frame {
        double displayTime{};
        bool shouldRender{};
        std::uint32_t viewCount{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionFrame toC(const Frame& value) noexcept {
            HaylenXrSessionFrame result{};
            result.header.type = HAYLEN_XR_SESSION_FRAME_TYPE;
            result.header.next = value.next;
            result.displayTime = value.displayTime;
            result.shouldRender = value.shouldRender;
            result.viewCount = value.viewCount;
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenXrSessionFrame& value) noexcept {
            Frame result;
            result.displayTime = value.displayTime;
            result.shouldRender = value.shouldRender;
            result.viewCount = value.viewCount;
            result.next = value.header.next;
            return result;
        }
    };

    // One view of a frame, such as an eye of a headset.
    struct View {
        SessionClient::Pose pose{};
        haylen::math::Vec4 fov{};
        std::uint32_t width{};
        std::uint32_t height{};
        float scale{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionView toC(const View& value) noexcept {
            HaylenXrSessionView result{};
            result.header.type = HAYLEN_XR_SESSION_VIEW_TYPE;
            result.header.next = value.next;
            result.pose = SessionClient::Pose::toC(value.pose);
            result.fov = haylen::core::ContractValues::toC(value.fov);
            result.width = value.width;
            result.height = value.height;
            result.scale = value.scale;
            return result;
        }
        [[nodiscard]] static View fromC(const HaylenXrSessionView& value) noexcept {
            View result;
            result.pose = SessionClient::Pose::fromC(value.pose);
            result.fov = haylen::core::ContractValues::fromC(value.fov);
            result.width = value.width;
            result.height = value.height;
            result.scale = value.scale;
            result.next = value.header.next;
            return result;
        }
    };

    // Where a space is in another one.
    struct Location {
        bool tracked{};
        SessionClient::Pose pose{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrSessionLocation toC(const Location& value) noexcept {
            HaylenXrSessionLocation result{};
            result.header.type = HAYLEN_XR_SESSION_LOCATION_TYPE;
            result.header.next = value.next;
            result.tracked = value.tracked;
            result.pose = SessionClient::Pose::toC(value.pose);
            return result;
        }
        [[nodiscard]] static Location fromC(const HaylenXrSessionLocation& value) noexcept {
            Location result;
            result.tracked = value.tracked;
            result.pose = SessionClient::Pose::fromC(value.pose);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.xr.Session";

    SessionClient() = default;
    explicit SessionClient(HaylenObject object) noexcept : table(static_cast<const HaylenXrSessionTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] SessionClient::State getState() const noexcept {
        return static_cast<SessionClient::State>(table->getState(self));
    }

    [[nodiscard]] SessionClient::Frame beginFrame() const {
        HaylenXrSessionFrame result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->beginFrame(self, &result, failure.getError());
        failure.check(code, kName, "beginFrame");
        return SessionClient::Frame::fromC(result);
    }

    [[nodiscard]] SessionClient::View getView(std::uint32_t index) const {
        HaylenXrSessionView result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getView(self, index, &result, failure.getError());
        failure.check(code, kName, "getView");
        return SessionClient::View::fromC(result);
    }

    [[nodiscard]] SessionClient::Location locate(SessionClient::Space space, SessionClient::Space base) const {
        HaylenXrSessionLocation result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->locate(self, static_cast<std::uint32_t>(space), static_cast<std::uint32_t>(base), &result, failure.getError());
        failure.check(code, kName, "locate");
        return SessionClient::Location::fromC(result);
    }

    void endFrame() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->endFrame(self, failure.getError());
        failure.check(code, kName, "endFrame");
    }

    [[nodiscard]] std::uint32_t getFrameRateCount() const noexcept {
        return table->getFrameRateCount(self);
    }

    [[nodiscard]] float getOfferedFrameRate(std::uint32_t index) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getOfferedFrameRate(self, index, &result, failure.getError());
        failure.check(code, kName, "getOfferedFrameRate");
        return result;
    }

    [[nodiscard]] float getFrameRate() const noexcept {
        return table->getFrameRate(self);
    }

    void requestFrameRate(float rate) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->requestFrameRate(self, rate, failure.getError());
        failure.check(code, kName, "requestFrameRate");
    }

    void close() const noexcept {
        table->close(self);
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenXrSessionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::xr

namespace haylen::core {

template <> struct EnumNames<haylen::xr::SessionClient::State> : EnumTable<haylen::xr::SessionClient::State> {
    static constexpr std::array<Entry, 8> kNames{{{"idle", Value::Idle}, {"ready", Value::Ready}, {"running", Value::Running}, {"visible", Value::Visible}, {"focused", Value::Focused}, {"stopping", Value::Stopping}, {"lost", Value::Lost}, {"ended", Value::Ended}}};
};

template <> struct EnumNames<haylen::xr::SessionClient::Space> : EnumTable<haylen::xr::SessionClient::Space> {
    static constexpr std::array<Entry, 5> kNames{{{"local", Value::Local}, {"localFloor", Value::LocalFloor}, {"stage", Value::Stage}, {"unbounded", Value::Unbounded}, {"viewer", Value::Viewer}}};
};

template <> struct EnumNames<haylen::xr::SessionClient::EventKind> : EnumTable<haylen::xr::SessionClient::EventKind> {
    static constexpr std::array<Entry, 4> kNames{{{"stateChanged", Value::StateChanged}, {"denied", Value::Denied}, {"unsupported", Value::Unsupported}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
