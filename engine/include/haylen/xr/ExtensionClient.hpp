// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `f8ef424cb76c8235a9a78832142fedc511fcb49c6ea120b91978e9789fd1de40`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenXr.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"

namespace haylen::xr {

// The client of the interface `haylen.xr.Extension`, which calls the table of its provider. An extension of the sessions of XR, which a plugin adds to `Extensions` for a feature that a runtime offers behind a permission or an extension of its API, such as the joints of the hands, the planes and the meshes of the world, persistent anchors, the gaze, the face or the body. Before a runtime opens a session, the engine asks every extension for the features of that runtime that it needs, and adds them to the request, so a runtime of OpenXR enables the extensions of its API and a browser asks for the features of WebXR. Once the session opened, the extension reaches the system through the handles of `Session.getNative`, reads what it tracks in every frame and publishes it through the `Tracking` that it received, which the app reads as the hands, planes, meshes and anchors of the session. The plugin owns the permission of the feature and asks for it through the permission contract before the app opens the session.
class ExtensionClient final {
  public:
    // A feature of a runtime that an extension needs.
    struct Feature {
        static constexpr std::uint64_t kType = HAYLEN_XR_EXTENSION_FEATURE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.xr.Extension.Feature";

        std::string_view name{};
        bool required{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenXrExtensionFeature toC(const Feature& value) noexcept {
            HaylenXrExtensionFeature result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.required = value.required;
            return result;
        }
        [[nodiscard]] static Feature fromC(const HaylenXrExtensionFeature& value) noexcept {
            Feature result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.required = value.required;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.xr.Extension";

    ExtensionClient() = default;
    explicit ExtensionClient(HaylenObject object) noexcept : table(static_cast<const HaylenXrExtensionTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getName == nullptr) {
            return "the function \"getName\"";
        }
        if (table->listFeatures == nullptr) {
            return "the function \"listFeatures\"";
        }
        return {};
    }

    [[nodiscard]] std::string_view getName() const noexcept {
        return haylen::core::ContractValues::fromC(table->getName(self));
    }

    void listFeatures(std::string_view runtime, RuntimeClient::Mode mode, HaylenSink features) const noexcept {
        table->listFeatures(self, haylen::core::ContractValues::toC(runtime), static_cast<std::uint32_t>(mode), features);
    }

    void start(SessionClient session, TrackingClient tracking) const {
        if (table->start == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->start(self, session.getObject(), tracking.getObject(), failure.getError());
        failure.check(code, kName, "start");
    }

    void update(SessionClient session, const SessionClient::Frame& frame) const {
        if (table->update == nullptr) {
            return;
        }
        const HaylenXrSessionFrame frameValue = SessionClient::Frame::toC(frame);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, session.getObject(), &frameValue, failure.getError());
        failure.check(code, kName, "update");
    }

    void stop(SessionClient session) const noexcept {
        if (table->stop == nullptr) {
            return;
        }
        table->stop(self, session.getObject());
    }

  private:
    const HaylenXrExtensionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::xr
