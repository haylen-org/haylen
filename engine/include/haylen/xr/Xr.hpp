#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/DevicesClient.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/xr/Extensions.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/RuntimesProvider.hpp"
#include "haylen/xr/Session.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::xr {

// The XR of an app, which the built-in plugin `haylen.xr` provides: the runtimes of XR that the engine, the platform and plugins add, as the registry `haylen.xr.Runtimes`, the extensions of plugins, as the registry `haylen.xr.Extensions`, and the sessions that the app opens on them. A question for a mode asks the runtimes from the one added last to the first, and the first that grants the mode, or that grants it once the person agrees, answers it, so a plugin that adds a runtime serves its modes before the runtimes of the engine. While a session runs, the plugin asks the engine for every frame and reads the frame of the runtime before the app updates.
class Xr final : public RuntimesProvider {
  public:
    static constexpr std::string_view kService = "haylen.xr.Xr";

    // The event of a session that took another state, which scripts hear as `xrSessionStateChanged`.
    struct SessionStateChanged {
        Session::State state = Session::State::Idle;
        Session::Mode mode = Session::Mode::Inline;

        static void describe(core::TypeBuilder<SessionStateChanged>& type) {
            type.name("XrSessionStateChanged").category(core::TypeDescriptor::Category::Event).field<&SessionStateChanged::state>("state").field<&SessionStateChanged::mode>("mode");
        }
    };

    // The event of a session whose runtime has other bounds of the area that the person walks in, with the area inside them in square meters, 0 for a runtime that no longer knows any, which scripts hear as `xrBoundsChanged`.
    struct BoundsChanged {
        float area = 0.0F;

        static void describe(core::TypeBuilder<BoundsChanged>& type) {
            type.name("XrBoundsChanged").category(core::TypeDescriptor::Category::Event).field<&BoundsChanged::area>("area");
        }
    };

    // The event of a session whose bounds hold the head of the person on the other side than before, once the session first knows on which side the head is and whenever the head goes to the other side, which scripts hear as `xrBoundsCrossed`.
    struct BoundsCrossed {
        bool inside = false;

        static void describe(core::TypeBuilder<BoundsCrossed>& type) {
            type.name("XrBoundsCrossed").category(core::TypeDescriptor::Category::Event).field<&BoundsCrossed::inside>("inside");
        }
    };

    // The event of a hand of the person that a session tracks from now on, or no longer, which scripts hear as `xrHandChanged`.
    struct HandChanged {
        Session::Handedness handedness = Session::Handedness::None;
        bool tracked = false;

        static void describe(core::TypeBuilder<HandChanged>& type) {
            type.name("XrHandChanged").category(core::TypeDescriptor::Category::Event).field<&HandChanged::handedness>("handedness").field<&HandChanged::tracked>("tracked");
        }
    };

    // The event of the body that a session tracks from now on, or no longer, which scripts hear as `xrBodyChanged`.
    struct BodyChanged {
        bool tracked = false;

        static void describe(core::TypeBuilder<BodyChanged>& type) {
            type.name("XrBodyChanged").category(core::TypeDescriptor::Category::Event).field<&BodyChanged::tracked>("tracked");
        }
    };

    // The event of the face that a session tracks from now on, or no longer, which scripts hear as `xrFaceChanged`.
    struct FaceChanged {
        bool tracked = false;

        static void describe(core::TypeBuilder<FaceChanged>& type) {
            type.name("XrFaceChanged").category(core::TypeDescriptor::Category::Event).field<&FaceChanged::tracked>("tracked");
        }
    };

    // The event of a plane of the world that a session found, that changed its outline, its alignment or its label, or that the session lost, which scripts hear as `xrPlaneChanged`.
    struct PlaneChanged {
        std::uint64_t id = 0;
        Session::Change change = Session::Change::Added;

        static void describe(core::TypeBuilder<PlaneChanged>& type) {
            type.name("XrPlaneChanged").category(core::TypeDescriptor::Category::Event).field<&PlaneChanged::id>("id").field<&PlaneChanged::change>("change");
        }
    };

    // The event of a mesh of the world that a session found, that changed or that the session lost, which scripts hear as `xrSceneMeshChanged`.
    struct SceneMeshChanged {
        std::uint64_t id = 0;
        Session::Change change = Session::Change::Added;

        static void describe(core::TypeBuilder<SceneMeshChanged>& type) {
            type.name("XrSceneMeshChanged").category(core::TypeDescriptor::Category::Event).field<&SceneMeshChanged::id>("id").field<&SceneMeshChanged::change>("change");
        }
    };

    // The event of an anchor that a session added, that the runtime lost or found again, or that left the session, which scripts hear as `xrAnchorChanged`.
    struct AnchorChanged {
        std::uint64_t id = 0;
        Session::Change change = Session::Change::Added;

        static void describe(core::TypeBuilder<AnchorChanged>& type) {
            type.name("XrAnchorChanged").category(core::TypeDescriptor::Category::Event).field<&AnchorChanged::id>("id").field<&AnchorChanged::change>("change");
        }
    };

    // Why the app has no session: the person or the system refused it, the runtime lacks the mode or a feature that the session needs, or the runtime failed to open it.
    enum class Refusal : std::uint8_t {
        Denied,
        Unsupported,
        Failed,
    };

    // The answer of `requestSession`: the session once the system made it, or why there is none, with the sentence that says why and what to do.
    struct Opening {
        std::shared_ptr<Session> session;
        std::optional<Refusal> refusal;
        std::string message;
    };

    using SupportDone = std::function<void(const platform::SystemAnswer& answer)>;
    using OpeningDone = std::function<void(Opening opening)>;

    // Tells whether a runtime runs sessions of the mode, and calls the function once on the frame thread with `granted`, `prompt` where the runtime asks the person first, or `denied` or `unsupported` with the reasons of every runtime it asked, unless the owner ended before.
    void getSupport(Session::Mode mode, const core::Lifetime& owner, SupportDone done);

    // Asks the runtime that grants the mode first for a session, and calls the function once on the frame thread with the session once the system made it, or with why there is none, unless the owner ended before. An immersive session that another request opened while the runtimes answered this one fails it. The session belongs to the owner and ends with it. Throws what `checkRequest` throws.
    void requestSession(Session::Options options, const core::Lifetime& owner, OpeningDone done);

    // Throws `std::invalid_argument` for a request of an immersive session while another immersive session is open, since the person sees one immersive world at a time.
    void checkRequest(const Session::Options& options) const;

    // The sessions that the app opened and that have not ended, in the order they were asked for.
    [[nodiscard]] std::span<const std::shared_ptr<Session>> getSessions() const noexcept {
        return sessions;
    }

    // The extensions of plugins, which every session that opens asks for the features of its runtime and tells of its frames.
    [[nodiscard]] Extensions& getExtensions() noexcept {
        return extensions;
    }

    HaylenHandle add(RuntimeClient runtime, HaylenOwner owner) override;
    void remove(HaylenHandle runtime) override;

    // The plugin calls these once it starts and stops, as the frames begin and end, and once a frame went by, so the sessions whose owners ended let their runtimes go.
    void start(core::Engine& engine, core::LifetimesClient lifetimes, input::DevicesClient inputDevices);
    void stop() noexcept;
    void beginFrames();
    void endFrames();
    void collect();

    // Ends every immersive session, whose runtime draws through the GPU device that was lost, as its runtime ends one, so the app hears it and may open another.
    void loseDevice();

  private:
    // A runtime in the order of the runtimes, with the source of the lifetime that ends when it leaves.
    struct Listed {
        HaylenHandle handle = 0;
        std::unique_ptr<core::LifetimeSource> presence;
    };

    // One question for a mode, which asks the runtimes one after another from a snapshot of their order.
    struct Inquiry {
        Session::Mode mode = Session::Mode::Inline;
        std::vector<HaylenHandle> runtimes;
        std::size_t next = 0;
        bool denied = false;
        std::string reasons;
        core::Lifetime owner;
        std::function<void(const platform::SystemAnswer& answer, std::optional<HaylenHandle> runtime)> done;
    };

    // A feature of a runtime that an extension needs.
    struct Feature {
        std::string name;
        bool required = false;
    };

    // A request whose session the runtime still opens, which answers once the session reports its first state.
    struct Pending {
        std::shared_ptr<Session> session;
        OpeningDone done;
    };

    [[nodiscard]] bool hasImmersiveSession() const noexcept;
    void ask(const std::shared_ptr<Inquiry>& inquiry);
    void hearSupport(const std::shared_ptr<Inquiry>& inquiry, HaylenHandle runtime, const core::Result<const RuntimeClient::Support*>& answer);
    static void finish(const std::shared_ptr<Inquiry>& inquiry);

    void inquire(Session::Mode mode, const core::Lifetime& owner, std::function<void(const platform::SystemAnswer& answer, std::optional<HaylenHandle> runtime)> done);
    void open(const Session::Options& options, Session::Space space, HaylenHandle handle, const core::Lifetime& owner, OpeningDone done);
    void forget(HaylenHandle runtime);
    void hear(Session& session, const SessionClient::Event& event);
    void attachExtensions(Session& session);
    void publishTracking();
    static void collectFeature(void* user, const void* item);
    [[nodiscard]] static std::vector<RuntimeClient::ActionBinding> listActions(const input::ActionMap& map);
    [[nodiscard]] static std::optional<RuntimeClient::ActionBinding> readActionBinding(const input::ActionMap::Action& action, const input::ActionMap::Binding& binding);
    void answer(Session& session, Opening opening);

    static constexpr std::string_view kSecondSession = "An immersive session of XR is open already. Close it before you ask for another one.";

    core::Engine* engine = nullptr;
    input::DevicesClient devices;
    core::LifetimesClient owners;
    HaylenOwner devicesOwner = 0;
    std::optional<core::ContractRegistry<RuntimeClient>> runtimes;
    std::vector<Listed> order;
    std::vector<std::shared_ptr<Session>> sessions;
    std::vector<Pending> pending;
    std::vector<BoundsCrossed> crossings;
    std::vector<Session::TrackingChange> trackingChanges;
    Extensions extensions;
    std::unique_ptr<core::LifetimeSource> alive;
};

} // namespace haylen::xr

namespace haylen::core {

template <> struct EnumNames<haylen::xr::Xr::Refusal> : EnumTable<haylen::xr::Xr::Refusal> {
    static constexpr std::array<Entry, 3> kNames{{{"denied", Value::Denied}, {"unsupported", Value::Unsupported}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
