#include "platform/windows/WindowsNetwork.hpp"

#include <ocidl.h>

#include <utility>

#include "haylen/platform/Event.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/Player.hpp"

namespace haylen::platform {

using Microsoft::WRL::ComPtr;

// The thread that observes is a single-threaded apartment, whose messages deliver the changes.
void WindowsNetwork::observe() {
    const HRESULT started = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(started) && started != RPC_E_CHANGED_MODE) {
        return;
    }

    initialized = SUCCEEDED(started);
    if (FAILED(CoCreateInstance(__uuidof(NetworkListManager), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&manager)))) {
        return;
    }

    ComPtr<IConnectionPointContainer> container;
    if (FAILED(manager.As(&container)) || FAILED(container->FindConnectionPoint(__uuidof(INetworkListManagerEvents), &point))) {
        return;
    }

    const ComPtr<Sink> sink = Microsoft::WRL::Make<Sink>();
    if (FAILED(point->Advise(sink.Get(), &cookie))) {
        cookie = 0;
        return;
    }

    NLM_CONNECTIVITY connectivity = NLM_CONNECTIVITY_DISCONNECTED;
    if (SUCCEEDED(manager->GetConnectivity(&connectivity))) {
        report(connectivity);
    }
}

void WindowsNetwork::stop() {
    if (cookie != 0) {
        point->Unadvise(cookie);
        cookie = 0;
    }

    point.Reset();
    manager.Reset();
    if (std::exchange(initialized, false)) {
        CoUninitialize();
    }
}

HRESULT STDMETHODCALLTYPE WindowsNetwork::Sink::ConnectivityChanged(NLM_CONNECTIVITY connectivity) {
    BoundaryGuard::run(__func__, [&] { report(connectivity); });
    return S_OK;
}

void WindowsNetwork::report(NLM_CONNECTIVITY connectivity) {
    Player::postEvent({.type = Event::Type::NetworkChanged, .online = (connectivity & kConnected) != 0});
}

} // namespace haylen::platform
