#include "runtime/windows/AudioRoute.hpp"

#include <propidl.h>
#include <wrl/client.h>

namespace haylen::platform::windows {

using Microsoft::WRL::ComPtr;

std::uint32_t AudioRoute::getChannels() noexcept {
    return 0;
}

// The output of Windows opens every channel of its route, so the mixer never asks it for channels.
void AudioRoute::request(std::uint32_t) {}

std::uint32_t AudioRoute::getChanges() noexcept {
    return 0;
}

// The frame thread may already be an apartment of COM, which the call joins, and a call that started COM on it ends it again.
AudioRouteClient::Headphones AudioRoute::getHeadphones() noexcept {
    const HRESULT started = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(started) && started != RPC_E_CHANGED_MODE) {
        return AudioRouteClient::Headphones::Unknown;
    }

    const AudioRouteClient::Headphones headphones = readHeadphones();
    if (SUCCEEDED(started)) {
        CoUninitialize();
    }

    return headphones;
}

AudioRouteClient::Headphones AudioRoute::readHeadphones() {
    ComPtr<IMMDeviceEnumerator> enumerator;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator)))) {
        return AudioRouteClient::Headphones::Unknown;
    }

    ComPtr<IMMDevice> device;
    ComPtr<IPropertyStore> properties;
    if (FAILED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device)) || FAILED(device->OpenPropertyStore(STGM_READ, &properties))) {
        return AudioRouteClient::Headphones::Unknown;
    }

    PROPVARIANT value;
    PropVariantInit(&value);
    if (FAILED(properties->GetValue(kFormFactor, &value))) {
        return AudioRouteClient::Headphones::Unknown;
    }

    const AudioRouteClient::Headphones headphones = value.vt == VT_UI4 ? toHeadphones(value.ulVal) : AudioRouteClient::Headphones::Unknown;
    PropVariantClear(&value);
    return headphones;
}

AudioRouteClient::Headphones AudioRoute::toHeadphones(UINT formFactor) noexcept {
    switch (formFactor) {
    case EndpointFormFactor::Headphones:
    case EndpointFormFactor::Headset:
    case EndpointFormFactor::Handset:
        return AudioRouteClient::Headphones::Connected;
    case EndpointFormFactor::Speakers:
    case EndpointFormFactor::LineLevel:
    case EndpointFormFactor::SPDIF:
    case EndpointFormFactor::DigitalAudioDisplayDevice:
        return AudioRouteClient::Headphones::Disconnected;
    default:
        return AudioRouteClient::Headphones::Unknown;
    }
}

} // namespace haylen::platform::windows
