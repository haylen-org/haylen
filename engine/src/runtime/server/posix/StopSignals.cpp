#include "runtime/server/StopSignals.hpp"

#include <pthread.h>
#include <signal.h>

#include <system_error>

namespace haylen::platform::server {

// The signals stay blocked on every thread that the process starts from now on, so only the waiter takes them, through `sigwait`, without a handler that runs at an arbitrary point.
void StopSignals::listen() {
    sigset_t signals;
    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGTERM);
    if (const int error = pthread_sigmask(SIG_BLOCK, &signals, nullptr); error != 0) {
        throw std::system_error(error, std::generic_category(), "The server could not take the stop signals of the system");
    }

    waiter = std::thread(&StopSignals::wait, this);
    listening = true;
}

void StopSignals::wait() {
    sigset_t signals;
    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGTERM);

    while (true) {
        int signal = 0;
        if (sigwait(&signals, &signal) != 0 || ending.load(std::memory_order_acquire)) {
            return;
        }

        receive();
    }
}

// The waiter ends on a signal of its own, which it takes as the end since the flag is set first.
StopSignals::~StopSignals() {
    if (!listening) {
        return;
    }

    ending.store(true, std::memory_order_release);
    pthread_kill(waiter.native_handle(), SIGTERM);
    waiter.join();
}

} // namespace haylen::platform::server
