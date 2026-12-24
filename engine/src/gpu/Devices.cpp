#include "haylen/gpu/Devices.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

#include "gpu/BuiltInDevices.hpp"
#include "gpu/NullDevice.hpp"

namespace haylen::gpu {

std::vector<Devices::Entry>& Devices::getEntries() {
    static std::vector<Entry>& entries = makeEntries();
    std::erase_if(entries, [](const Entry& entry) { return entry.owner.isEnded(); });
    return entries;
}

// The devices of the build lie under every provider that plugins add, with an owner that never ends.
std::vector<Devices::Entry>& Devices::makeEntries() {
    auto& entries = *new std::vector<Entry>();
    for (const Api api : kDefaultOrder) {
        if (std::unique_ptr<Provider> provider = BuiltInDevices::find(api)) {
            entries.push_back({.api = api, .provider = std::move(provider), .owner = {}});
        }
    }

    return entries;
}

Devices::Provider* Devices::findProvider(Api api, const Provider* above) {
    const std::vector<Entry>& entries = getEntries();
    auto from = entries.rbegin();
    if (above != nullptr) {
        from = std::ranges::find(entries.rbegin(), entries.rend(), above, [](const Entry& entry) { return entry.provider.get(); });
        if (from == entries.rend()) {
            return nullptr;
        }

        ++from;
    }

    const auto found = std::ranges::find(from, entries.rend(), api, &Entry::api);
    return found == entries.rend() ? nullptr : found->provider.get();
}

void Devices::throwMissing(Api api) {
    throw std::runtime_error(std::format("This build has no device of the graphics API \"{}\". Add it to \"HAYLEN_GRAPHICS_APIS\" when the engine is built, or add the plugin that provides it.", core::EnumNames<Api>::name(api)));
}

std::vector<Api> Devices::getApis() {
    std::vector<Api> apis;
    for (const Api api : kDefaultOrder) {
        if (findProvider(api) != nullptr) {
            apis.push_back(api);
        }
    }

    return apis;
}

std::vector<Api> Devices::order(std::span<const Api> preferred) {
    const std::vector<Api> available = getApis();
    std::vector<Api> ordered;
    ordered.reserve(available.size());
    // clang-format off
    const auto add = [&ordered, &available](Api api) {
        if (std::ranges::find(available, api) != available.end() && std::ranges::find(ordered, api) == ordered.end()) {
            ordered.push_back(api);
        }
    };
    // clang-format on
    std::ranges::for_each(preferred, add);
    std::ranges::for_each(available, add);
    return ordered;
}

void Devices::add(Api api, std::unique_ptr<Provider> provider, core::Lifetime owner) {
    if (api == Api::None) {
        throw std::runtime_error("The graphics API \"none\" names no device, so no provider can make its devices.");
    }

    getEntries().push_back({.api = api, .provider = std::move(provider), .owner = std::move(owner)});
}

void Devices::remove(const Provider& provider) noexcept {
    std::erase_if(getEntries(), [&provider](const Entry& entry) { return entry.provider.get() == &provider; });
}

bool Devices::usesGlContext(Api api) noexcept {
    return api == Api::OpenGl || api == Api::OpenGlEs || api == Api::WebGl2;
}

// An API without a provider is ready at once, so `create` reports what is missing.
bool Devices::prepare(Api api, const DeviceOptions& options) {
    Provider* provider = findProvider(api);
    return provider == nullptr || provider->prepare(options);
}

std::unique_ptr<Device> Devices::create(Api api, const std::optional<Surface>& surface, const DeviceOptions& options) {
    Provider* provider = findProvider(api);
    if (provider == nullptr) {
        throwMissing(api);
    }

    return provider->create(surface, options);
}

bool Devices::prepareUnder(Api api, const Provider& above, const DeviceOptions& options) {
    Provider* provider = findProvider(api, &above);
    return provider == nullptr || provider->prepare(options);
}

std::unique_ptr<Device> Devices::createUnder(Api api, const Provider& above, const std::optional<Surface>& surface, const DeviceOptions& options) {
    Provider* provider = findProvider(api, &above);
    if (provider == nullptr) {
        throwMissing(api);
    }

    return provider->create(surface, options);
}

std::unique_ptr<Device> Devices::createChecking(Api api, Language language) {
    return std::make_unique<NullDevice>(language, NullDevice::getDefaultCapabilities(), api);
}

std::unique_ptr<Device> Devices::createLost(const Device& lost) {
    auto device = std::make_unique<NullDevice>(lost.getLanguage(), lost.getCapabilities(), lost.getApi());
    device->lose();
    return device;
}

} // namespace haylen::gpu
