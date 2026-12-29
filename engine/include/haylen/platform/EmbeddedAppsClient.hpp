// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `f586b2c6460555b4a11cea0f362daaad4cf4e3b1be80aad02f8c792fb74bcfd7`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/LogClient.hpp"
#include "haylen/io/PackageClient.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/DeviceScreenClient.hpp"
#include "haylen/platform/EdgeInsets.hpp"
#include "haylen/platform/EventQueueClient.hpp"
#include "haylen/platform/WindowClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.EmbeddedApps`, which calls the table of its provider. The apps that this app runs inside it, each with an engine, a package, services and storage of its own over a surface that this app shows as a texture, such as the preview of an editor, a mini game or an app that a plugin downloaded. An error, a code that never ends or a quit of an embedded app stops it alone.
class EmbeddedAppsClient final {
  public:
    // Whether an embedded app runs.
    enum class Status : std::uint32_t {
        Stopped,
        Running,
        Paused,
    };

    // Whether the console of an embedded app takes lines.
    enum class Console : std::uint32_t {
        Automatic,
        On,
        Off,
    };

    // What an embedded app tells this app.
    enum class EventKind : std::uint32_t {
        Status,
        Log,
        Error,
        Message,
        Window,
        Quit,
    };

    // The surface that an embedded app draws into and sees as its window.
    struct Surface {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_EMBEDDED_APPS_SURFACE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.EmbeddedApps.Surface";

        haylen::math::Vec2 size{};
        float pixelDensity{};
        EdgeInsets safeArea{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformEmbeddedAppsSurface toC(const Surface& value) noexcept {
            HaylenPlatformEmbeddedAppsSurface result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.size = haylen::core::ContractValues::toC(value.size);
            result.pixelDensity = value.pixelDensity;
            result.safeArea = EdgeInsets::toC(value.safeArea);
            return result;
        }
        [[nodiscard]] static Surface fromC(const HaylenPlatformEmbeddedAppsSurface& value) noexcept {
            Surface result;
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.pixelDensity = value.pixelDensity;
            result.safeArea = EdgeInsets::fromC(value.safeArea);
            result.next = value.header.next;
            return result;
        }
    };

    // How an embedded app runs.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_EMBEDDED_APPS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.EmbeddedApps.Options";

        std::string_view path{};
        haylen::io::PackageClient package{};
        std::string_view location{};
        EmbeddedAppsClient::Surface surface{};
        std::span<const HaylenString> arguments{};
        bool nativeAccess{};
        double executionBudget{};
        std::uint64_t memoryBudget{};
        std::string_view bus{};
        std::string_view developmentServer{};
        EmbeddedAppsClient::Console console{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformEmbeddedAppsOptions toC(const Options& value) noexcept {
            HaylenPlatformEmbeddedAppsOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.path = haylen::core::ContractValues::toC(value.path);
            result.package = value.package.getObject();
            result.location = haylen::core::ContractValues::toC(value.location);
            result.surface = EmbeddedAppsClient::Surface::toC(value.surface);
            result.arguments = value.arguments.data();
            result.argumentsCount = value.arguments.size();
            result.nativeAccess = value.nativeAccess;
            result.executionBudget = value.executionBudget;
            result.memoryBudget = value.memoryBudget;
            result.bus = haylen::core::ContractValues::toC(value.bus);
            result.developmentServer = haylen::core::ContractValues::toC(value.developmentServer);
            result.console = static_cast<std::uint32_t>(value.console);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenPlatformEmbeddedAppsOptions& value) noexcept {
            Options result;
            result.path = haylen::core::ContractValues::fromC(value.path);
            result.package = haylen::io::PackageClient(value.package);
            result.location = haylen::core::ContractValues::fromC(value.location);
            result.surface = EmbeddedAppsClient::Surface::fromC(value.surface);
            result.arguments = value.argumentsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.arguments, value.argumentsCount);
            result.nativeAccess = value.nativeAccess;
            result.executionBudget = value.executionBudget;
            result.memoryBudget = value.memoryBudget;
            result.bus = haylen::core::ContractValues::fromC(value.bus);
            result.developmentServer = haylen::core::ContractValues::fromC(value.developmentServer);
            result.console = static_cast<EmbeddedAppsClient::Console>(value.console);
            result.next = value.header.next;
            return result;
        }
    };

    // What an embedded app tells this app, whose fields beyond `kind` carry what the kind tells. Its texts are valid while the listener runs.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_EMBEDDED_APPS_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.EmbeddedApps.Event";

        EmbeddedAppsClient::EventKind kind{};
        std::string_view text{};
        haylen::core::LogClient::Level level{};
        std::string_view code{};
        std::string_view message{};
        std::string_view phase{};
        std::string_view file{};
        std::uint32_t line{};
        std::string_view traceback{};
        std::string_view name{};
        std::string_view data{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformEmbeddedAppsEvent toC(const Event& value) noexcept {
            HaylenPlatformEmbeddedAppsEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.text = haylen::core::ContractValues::toC(value.text);
            result.level = static_cast<std::uint32_t>(value.level);
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            result.phase = haylen::core::ContractValues::toC(value.phase);
            result.file = haylen::core::ContractValues::toC(value.file);
            result.line = value.line;
            result.traceback = haylen::core::ContractValues::toC(value.traceback);
            result.name = haylen::core::ContractValues::toC(value.name);
            result.data = haylen::core::ContractValues::toC(value.data);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenPlatformEmbeddedAppsEvent& value) noexcept {
            Event result;
            result.kind = static_cast<EmbeddedAppsClient::EventKind>(value.kind);
            result.text = haylen::core::ContractValues::fromC(value.text);
            result.level = static_cast<haylen::core::LogClient::Level>(value.level);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.phase = haylen::core::ContractValues::fromC(value.phase);
            result.file = haylen::core::ContractValues::fromC(value.file);
            result.line = value.line;
            result.traceback = haylen::core::ContractValues::fromC(value.traceback);
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.next = value.header.next;
            return result;
        }
    };

    // What an embedded app is now. Its texts are valid until the next call.
    struct State {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_EMBEDDED_APPS_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.EmbeddedApps.State";

        EmbeddedAppsClient::Status status{};
        std::uint64_t id{};
        EmbeddedAppsClient::Surface surface{};
        bool focused{};
        std::uint32_t exitStatus{};
        std::string_view title{};
        bool fullscreen{};
        WindowClient::Cursor cursor{};
        WindowClient::MouseMode mouseMode{};
        DeviceScreenClient::Orientation orientation{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformEmbeddedAppsState toC(const State& value) noexcept {
            HaylenPlatformEmbeddedAppsState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.status = static_cast<std::uint32_t>(value.status);
            result.id = value.id;
            result.surface = EmbeddedAppsClient::Surface::toC(value.surface);
            result.focused = value.focused;
            result.exitStatus = value.exitStatus;
            result.title = haylen::core::ContractValues::toC(value.title);
            result.fullscreen = value.fullscreen;
            result.cursor = static_cast<std::uint32_t>(value.cursor);
            result.mouseMode = static_cast<std::uint32_t>(value.mouseMode);
            result.orientation = static_cast<std::uint32_t>(value.orientation);
            return result;
        }
        [[nodiscard]] static State fromC(const HaylenPlatformEmbeddedAppsState& value) noexcept {
            State result;
            result.status = static_cast<EmbeddedAppsClient::Status>(value.status);
            result.id = value.id;
            result.surface = EmbeddedAppsClient::Surface::fromC(value.surface);
            result.focused = value.focused;
            result.exitStatus = value.exitStatus;
            result.title = haylen::core::ContractValues::fromC(value.title);
            result.fullscreen = value.fullscreen;
            result.cursor = static_cast<WindowClient::Cursor>(value.cursor);
            result.mouseMode = static_cast<WindowClient::MouseMode>(value.mouseMode);
            result.orientation = static_cast<DeviceScreenClient::Orientation>(value.orientation);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.EmbeddedApps";

    EmbeddedAppsClient() = default;
    explicit EmbeddedAppsClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformEmbeddedAppsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle open(const EmbeddedAppsClient::Options& options, HaylenCallback listener, HaylenOwner owner) const {
        const HaylenPlatformEmbeddedAppsOptions optionsValue = EmbeddedAppsClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, &optionsValue, listener, owner, &result, failure.getError());
        failure.check(code, kName, "open");
        return result;
    }

    void start(HaylenHandle app) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->start(self, app, failure.getError());
        failure.check(code, kName, "start");
    }

    void stop(HaylenHandle app) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->stop(self, app, failure.getError());
        failure.check(code, kName, "stop");
    }

    void restart(HaylenHandle app) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->restart(self, app, failure.getError());
        failure.check(code, kName, "restart");
    }

    void pause(HaylenHandle app) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pause(self, app, failure.getError());
        failure.check(code, kName, "pause");
    }

    void resume(HaylenHandle app) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->resume(self, app, failure.getError());
        failure.check(code, kName, "resume");
    }

    void setSurface(HaylenHandle app, const EmbeddedAppsClient::Surface& surface) const {
        const HaylenPlatformEmbeddedAppsSurface surfaceValue = EmbeddedAppsClient::Surface::toC(surface);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setSurface(self, app, &surfaceValue, failure.getError());
        failure.check(code, kName, "setSurface");
    }

    void focus(HaylenHandle app) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->focus(self, app, failure.getError());
        failure.check(code, kName, "focus");
    }

    void blur(HaylenHandle app) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->blur(self, app, failure.getError());
        failure.check(code, kName, "blur");
    }

    void setPlacement(HaylenHandle app, haylen::math::Rect2D area) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPlacement(self, app, haylen::core::ContractValues::toC(area), failure.getError());
        failure.check(code, kName, "setPlacement");
    }

    void postInput(HaylenHandle app, const EventQueueClient::Event& event) const {
        const HaylenPlatformEventQueueEvent eventValue = EventQueueClient::Event::toC(event);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->postInput(self, app, &eventValue, failure.getError());
        failure.check(code, kName, "postInput");
    }

    void send(HaylenHandle app, std::string_view name, std::string_view data) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->send(self, app, haylen::core::ContractValues::toC(name), haylen::core::ContractValues::toC(data), failure.getError());
        failure.check(code, kName, "send");
    }

    [[nodiscard]] EmbeddedAppsClient::State getState(HaylenHandle app) const {
        HaylenPlatformEmbeddedAppsState result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getState(self, app, &result, failure.getError());
        failure.check(code, kName, "getState");
        return EmbeddedAppsClient::State::fromC(result);
    }

    [[nodiscard]] HaylenHandle getTexture(HaylenHandle app, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTexture(self, app, owner, &result, failure.getError());
        failure.check(code, kName, "getTexture");
        return result;
    }

    void close(HaylenHandle app) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->close(self, app, failure.getError());
        failure.check(code, kName, "close");
    }

  private:
    const HaylenPlatformEmbeddedAppsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::EmbeddedAppsClient::Status> : EnumTable<haylen::platform::EmbeddedAppsClient::Status> {
    static constexpr std::array<Entry, 3> kNames{{{"stopped", Value::Stopped}, {"running", Value::Running}, {"paused", Value::Paused}}};
};

template <> struct EnumNames<haylen::platform::EmbeddedAppsClient::Console> : EnumTable<haylen::platform::EmbeddedAppsClient::Console> {
    static constexpr std::array<Entry, 3> kNames{{{"automatic", Value::Automatic}, {"on", Value::On}, {"off", Value::Off}}};
};

template <> struct EnumNames<haylen::platform::EmbeddedAppsClient::EventKind> : EnumTable<haylen::platform::EmbeddedAppsClient::EventKind> {
    static constexpr std::array<Entry, 6> kNames{{{"status", Value::Status}, {"log", Value::Log}, {"error", Value::Error}, {"message", Value::Message}, {"window", Value::Window}, {"quit", Value::Quit}}};
};

} // namespace haylen::core
