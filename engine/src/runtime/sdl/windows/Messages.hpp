#pragma once

#include <windows.h>

#include <SDL3/SDL_system.h>

#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/platform/WindowsMessageHookClient.hpp"
#include "haylen/platform/WindowsMessagesProvider.hpp"

namespace haylen::platform::sdl::windows {

// Provides `haylen.platform.WindowsMessages` on Windows through the message hook of SDL, which sees every message of the queue of the main thread before SDL translates and dispatches it. The hook of SDL is set while a hook of a plugin lasts, and the process keeps the one instance on the main thread, which runs the frames.
class Messages final : public WindowsMessagesProvider {
  public:
    explicit Messages(core::LifetimesClient lifetimes);
    Messages(const Messages&) = delete;
    Messages& operator=(const Messages&) = delete;
    ~Messages() override;

    [[nodiscard]] HaylenHandle add(WindowsMessageHookClient hook, HaylenOwner owner) override;
    void remove(HaylenHandle hook) override;

  private:
    static bool SDLCALL onMessage(void* user, MSG* message);

    // Shows the message to the hooks in the order they were added, and answers whether one of them kept it.
    [[nodiscard]] bool deliver(const MSG& message);

    core::ContractRegistry<WindowsMessageHookClient> registry;
};

} // namespace haylen::platform::sdl::windows
