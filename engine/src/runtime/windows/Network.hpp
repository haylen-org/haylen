#pragma once

#include <windows.h>

#include <netlistmgr.h>
#include <wrl/client.h>
#include <wrl/implements.h>

#include "runtime/SystemObserver.hpp"

namespace haylen::platform::windows {

// Follows whether the device reaches a network through the network list manager of Windows, whose connectivity changes reach the thread that observes, which runs the messages of the app. The device is online while any network gives it IPv4 or IPv6 connectivity, local or to the internet. A system without the manager leaves the network state unknown.
class Network final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

  private:
    static constexpr int kConnected = NLM_CONNECTIVITY_IPV4_SUBNET | NLM_CONNECTIVITY_IPV4_LOCALNETWORK | NLM_CONNECTIVITY_IPV4_INTERNET | NLM_CONNECTIVITY_IPV6_SUBNET | NLM_CONNECTIVITY_IPV6_LOCALNETWORK | NLM_CONNECTIVITY_IPV6_INTERNET;

    // The object that the manager calls with each change of the connectivity.
    class Sink final : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, INetworkListManagerEvents> {
      public:
        HRESULT STDMETHODCALLTYPE ConnectivityChanged(NLM_CONNECTIVITY connectivity) override;
    };

    static void report(NLM_CONNECTIVITY connectivity);

    Microsoft::WRL::ComPtr<INetworkListManager> manager;
    Microsoft::WRL::ComPtr<IConnectionPoint> point;
    DWORD cookie = 0;
    bool initialized = false;
};

} // namespace haylen::platform::windows
