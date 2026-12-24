#include "runtime/server/StopSignals.hpp"

#include <windows.h>

#include <atomic>
#include <format>
#include <memory>
#include <stdexcept>

#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/Process.hpp"

namespace haylen::platform::server {

void StopSignals::listen() {
    if (SetConsoleCtrlHandler(&StopSignals::handleConsole, TRUE) == FALSE) {
        throw std::runtime_error(std::format("The server cannot stop when the console asks it to, since Windows refused to hand it the stop events with the error {}.", GetLastError()));
    }

    listening = true;
}

StopSignals::~StopSignals() {
    if (listening) {
        ending->store(true, std::memory_order_release);
        ending->notify_all();
        SetConsoleCtrlHandler(&StopSignals::handleConsole, FALSE);
    }
}

// Control+C and Control+Break ask the server to stop, and so do a console that closes and a container that stops, where Windows ends the process as soon as the handler returns, or after a few seconds. The handler of those two therefore waits until the server ended, so the app quits and saves in the time that Windows leaves it.
int StopSignals::handleConsole(unsigned long type) noexcept {
    // clang-format off
    return BoundaryGuard::run(__func__, FALSE, [type] {
        if (type != CTRL_C_EVENT && type != CTRL_BREAK_EVENT && type != CTRL_CLOSE_EVENT && type != CTRL_SHUTDOWN_EVENT) {
            return FALSE;
        }

        auto& signals = Process::getCurrent().getCapabilities().get<StopSignals>();
        const std::shared_ptr<std::atomic<bool>> ended = signals.ending;
        signals.receive();
        if (type == CTRL_CLOSE_EVENT || type == CTRL_SHUTDOWN_EVENT) {
            ended->wait(false, std::memory_order_acquire);
        }

        return TRUE;
    });
    // clang-format on
}

} // namespace haylen::platform::server
