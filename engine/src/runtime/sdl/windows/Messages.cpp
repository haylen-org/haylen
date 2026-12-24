#include "runtime/sdl/windows/Messages.hpp"

#include <cstdint>
#include <exception>
#include <utility>

#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::platform::sdl::windows {

Messages::Messages(core::LifetimesClient lifetimes) : registry(WindowsMessagesClient::kName, std::move(lifetimes)) {
    // clang-format off
    registry.setLeaving([this](HaylenHandle) {
        if (registry.size() == 0) {
            SDL_SetWindowsMessageHook(nullptr, nullptr);
        }
    });
    // clang-format on
}

Messages::~Messages() {
    SDL_SetWindowsMessageHook(nullptr, nullptr);
}

HaylenHandle Messages::add(WindowsMessageHookClient hook, HaylenOwner owner) {
    const HaylenHandle handle = registry.add(hook, owner);
    SDL_SetWindowsMessageHook(&Messages::onMessage, this);
    return handle;
}

void Messages::remove(HaylenHandle hook) {
    registry.remove(hook);
}

// SDL lets a message that the hook answers with true go on to the window.
bool SDLCALL Messages::onMessage(void* user, MSG* message) {
    return BoundaryGuard::run(__func__, true, [&] { return !static_cast<Messages*>(user)->deliver(*message); });
}

// A hook that fails tells the log and lets the message go on to the hooks after it.
bool Messages::deliver(const MSG& message) {
    const WindowsMessageHookClient::Message seen{.window = reinterpret_cast<std::uint64_t>(message.hwnd), .message = message.message, .wParam = static_cast<std::uint64_t>(message.wParam), .lParam = static_cast<std::int64_t>(message.lParam)};
    bool kept = false;
    // clang-format off
    registry.forEach([&](HaylenHandle, const WindowsMessageHookClient& hook) {
        if (kept) {
            return;
        }

        try {
            kept = hook.message(seen);
        } catch (const std::exception& error) {
            core::Log::error("A hook of the messages of Windows failed to see a message: {}", core::ExceptionText::describe(error));
        }
    });
    // clang-format on
    return kept;
}

} // namespace haylen::platform::sdl::windows
