#include "gpu/DevicesService.hpp"

#include <format>
#include <memory>
#include <optional>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "gpu/ContractDeviceFactory.hpp"
#include "gpu/ContractDeviceOptions.hpp"
#include "gpu/ContractSurface.hpp"
#include "gpu/UnderDevice.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::gpu {

DevicesService::DevicesService(const core::LifetimesService& owners) : lifetimes(owners), entries([](const Entry& entry) { Devices::remove(*entry.provider); }) {}

HaylenHandle DevicesService::add(Api api, DeviceFactoryClient factory, HaylenOwner owner) {
    if (!factory.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The devices of a graphics API need the factory that makes them.");
    }

    if (api == Api::None || !core::EnumNames<Api>::indexOf(api)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A factory makes the devices of one graphics API that the engine has. Name it, such as \"vulkan\", or \"port\" for an API of your own.");
    }

    const core::Lifetime lifetime = lifetimes.toLifetime(owner);
    auto provider = std::make_unique<ContractDeviceFactory>(factory);
    const Entry entry{.api = api, .provider = provider.get()};
    Devices::add(api, std::move(provider), {});
    return entries.add(entry, lifetime);
}

void DevicesService::remove(HaylenHandle factory) {
    entries.remove(factory, std::format("The factory {} of GPU devices", factory));
}

void DevicesService::listApis(HaylenSink apis) {
    for (const Api api : Devices::getApis()) {
        const HaylenGpuDevicesApiEntry entry = DevicesClient::ApiEntry::toC({.api = api});
        apis.write(apis.user, &entry);
    }
}

const DevicesService::Entry& DevicesService::get(HaylenHandle factory) const {
    const Entry* const entry = entries.find(factory);
    if (entry == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The factory {} of GPU devices was removed or its owner ended.", factory));
    }

    return *entry;
}

bool DevicesService::prepareUnder(HaylenHandle factory, const DeviceFactoryClient::Options& options) {
    const Entry entry = get(factory);
    return Devices::prepareUnder(entry.api, *entry.provider, ContractDeviceOptions::read(options, entry.api));
}

GraphicsDeviceClient DevicesService::createUnder(HaylenHandle factory, const GraphicsDeviceClient::Surface& surface, const DeviceFactoryClient::Options& options) {
    const Entry entry = get(factory);
    const DeviceOptions read = ContractDeviceOptions::read(options, entry.api);
    if (options.offscreen) {
        return UnderDevice::lend(Devices::createUnder(entry.api, *entry.provider, std::nullopt, read), nullptr);
    }

    auto window = std::make_unique<ContractSurface>(surface);
    std::unique_ptr<Device> device = Devices::createUnder(entry.api, *entry.provider, window->get(), read);
    return UnderDevice::lend(std::move(device), std::move(window));
}

} // namespace haylen::gpu
