#import "runtime/apple/xr/Runtime.hpp"

#if TARGET_OS_VISION
#import <UIKit/UIKit.h>

#include <exception>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#import "runtime/apple/DisplayFrames.hpp"
#import "runtime/apple/xr/HaylenImmersiveSpaces.h"

namespace haylen::platform::apple::xr {

void Runtime::getSupport(haylen::xr::RuntimeClient::Mode mode, HaylenCallback done) {
    const core::ContractCallback answer(done);
    const std::optional<std::string> refusal = findRefusal(mode);
    const haylen::xr::RuntimeClient::SupportState state = refusal ? haylen::xr::RuntimeClient::SupportState::Unsupported : haylen::xr::RuntimeClient::SupportState::Granted;
    const haylen::xr::RuntimeClient::Support support{.state = state, .reason = refusal ? std::string_view(*refusal) : std::string_view()};
    answer.invoke(haylen::xr::RuntimeClient::Support::toC(support).header);
}

// The spaces are SwiftUI scenes of the app, which the app holds only for the kinds of sessions that it names.
std::optional<std::string> Runtime::findRefusal(haylen::xr::RuntimeClient::Mode mode) {
    if (mode == haylen::xr::RuntimeClient::Mode::Inline) {
        return "The runtime of visionOS shows immersive sessions, while inline sessions draw in the window of the app.";
    }

    if (!declares(mode)) {
        const std::string name(core::EnumNames<haylen::xr::RuntimeClient::Mode>::name(mode));
        return "The app holds no immersive space for sessions \"" + name + "\". Name \"" + name + "\" in \"xr.modes\" of \"haylen.json\" and build the app for visionOS 26 or later.";
    }

    return std::nullopt;
}

bool Runtime::declares(haylen::xr::RuntimeClient::Mode mode) {
    const Class type = NSClassFromString(@"HaylenImmersiveSpace");
    if (type == nil || ![type respondsToSelector:@selector(modes)] || ![type respondsToSelector:@selector(openSpace:failure:)]) {
        return false;
    }

    const std::string_view name = core::EnumNames<haylen::xr::RuntimeClient::Mode>::name(mode);
    NSString* const text = [[NSString alloc] initWithBytes:name.data() length:name.size() encoding:NSUTF8StringEncoding];
    return [[(Class<HaylenImmersiveSpaces>)type modes] containsObject:text];
}

// The session waits for its space, whose layer reaches it once the system shows the space, and ends with the reason why the system did not.
haylen::xr::SessionClient Runtime::open(const haylen::xr::RuntimeClient::Request& request, HaylenCallback events, haylen::xr::TrackingClient tracking) {
    core::ContractCallback callback(events);
    if (const std::optional<std::string> refusal = findRefusal(request.mode)) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, *refusal);
    }

    if (session != nullptr) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The immersive spaces of visionOS show one session at a time, and the app has one already.");
    }

    session = std::make_unique<Session>(*this, request, std::move(callback), tracking, Player::getGpuDevice()->getNativeHandles());
    listen();
    openSpace(request.mode);
    return session->getClient();
}

void Runtime::openSpace(haylen::xr::RuntimeClient::Mode mode) {
    const std::string_view identifier = mode == haylen::xr::RuntimeClient::Mode::ImmersiveAr ? kArSpace : kVrSpace;
    NSString* const text = [[NSString alloc] initWithBytes:identifier.data() length:identifier.size() encoding:NSUTF8StringEncoding];
    const Class<HaylenImmersiveSpaces> type = NSClassFromString(@"HaylenImmersiveSpace");
    // clang-format off
    [type openSpace:text failure:^(NSError* error) {
        BoundaryGuard::run("the opening of an immersive space", [&] {
            if (session != nullptr) {
                session->fail("The system did not open the immersive space of the session: " + std::string(error.localizedDescription.UTF8String));
            }
        });
    }];
    // clang-format on
}

// A space takes a moment to show, and the app may have closed its session meanwhile, so a space without a session that draws in it closes at once, since the person would stay in an empty one.
void Runtime::attach(cp_layer_renderer_t renderer) {
    if (session != nullptr) {
        session->attach(renderer);
    }

    if (session == nullptr || session->getState() == haylen::xr::SessionClient::State::Ended) {
        closeSpace();
    }
}

void Runtime::receive(const Session::SpatialEvent& event) {
    if (session != nullptr) {
        session->receive(event);
    }
}

void Runtime::setShown(bool value) {
    shown = value;
    Process::getCurrent().getCapabilities().get<DisplayFrames>().setImmersive(value);
}

// The space is the one scene of the app with the role of immersive spaces, which the system closes once the app asks.
void Runtime::closeSpace() {
    for (UISceneSession* scene in UIApplication.sharedApplication.openSessions) {
        if ([scene.role isEqualToString:UISceneSessionRoleImmersiveSpaceApplication]) {
            // clang-format off
            [UIApplication.sharedApplication requestSceneSessionDestruction:scene options:nil errorHandler:^(NSError* error) {
                BoundaryGuard::run("the closing of an immersive space", [&] { core::Log::error("The system did not close the immersive space of the app: {}", error.localizedDescription.UTF8String); });
            }];
            // clang-format on
        }
    }
}

void Runtime::forget() noexcept {
    if (shown) {
        // clang-format off
        BoundaryGuard::run(__func__, [this] {
            setShown(false);
            closeSpace();
        });
        // clang-format on
    }

    session.reset();
}

// The state of the layer changes outside the frames of the engine, so the runtime reads it once every frame of the player finished.
void Runtime::listen() {
    if (!listening) {
        Process::getCurrent().getEmbedding().listen(core::ContractCallback::make<core::EmbeddingClient::Report>(&Runtime::hearPlayer), {.owner = Process::getCurrent().getKernel().getOwner()});
        listening = true;
    }
}

void Runtime::hearPlayer(const core::EmbeddingClient::Report& report) {
    if (report.kind != core::EmbeddingClient::ReportKind::FrameFinished) {
        return;
    }

    Runtime* const runtime = Process::getCurrent().getCapabilities().find<Runtime>();
    if (runtime != nullptr && runtime->session != nullptr) {
        runtime->session->follow();
    }
}

} // namespace haylen::platform::apple::xr
#endif
