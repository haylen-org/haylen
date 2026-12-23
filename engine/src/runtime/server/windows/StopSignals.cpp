#include "runtime/server/StopSignals.hpp"

#include <windows.h>

#include <format>
#include <stdexcept>

#include "platform/BoundaryGuard.hpp"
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
        SetConsoleCtrlHandler(&StopSignals::handleConsole, FALSE);
    }
}

// Control+C and Control+Break ask the server to stop, and a console that closes ends the process once the handler returns, as Windows decides, so the server counts that event too and the app hears the request for the moment that Windows leaves it.
int StopSignals::handleConsole(unsigned long type) noexcept {
    // clang-format off
    return BoundaryGuard::run(__func__, FALSE, [type] {
        if (type != CTRL_C_EVENT && type != CTRL_BREAK_EVENT && type != CTRL_CLOSE_EVENT) {
            return FALSE;
        }

        Process::getCurrent().getCapabilities().get<StopSignals>().receive();
        return TRUE;
    });
    // clang-format on
}

} // namespace haylen::platform::server
