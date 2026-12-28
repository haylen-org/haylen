#include "haylen/core/Plugin.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::core {

void Plugin::start(Engine&) {}

void Plugin::stop(Engine&) {}

void Plugin::startProcess(Kernel&) {}

void Plugin::stopProcess(Kernel&) {}

void Plugin::releaseObjects() noexcept {}

void Plugin::describe(PluginDefinition& definition) {
    define(definition);
    describedId = definition.getId();
    definition.setEntries({.self = this, .start = &Plugin::startEntry, .stop = &Plugin::stopEntry, .startProcess = &Plugin::startProcessEntry, .stopProcess = &Plugin::stopProcessEntry});
}

HaylenOwner Plugin::getOwner() {
    if (stopping || (startedEngine == nullptr && startedKernel == nullptr)) {
        const std::string subject = describedId.empty() ? "A plugin that no app added yet" : std::format("The plugin \"{}\"", describedId);
        throw std::logic_error(std::format("{} has no owner now. The owner of a plugin lasts from its start until right before it stops, so call \"getOwner\" from \"start\" on and not in \"stop\".", subject));
    }

    Part& part = startedEngine != nullptr ? enginePart : processPart;
    if (part.owner == 0) {
        Kernel& kernel = startedEngine != nullptr ? startedEngine->getKernel() : *startedKernel;
        part.owner = kernel.getLifetimes().follow(part.source.getLifetime());
    }

    return part.owner;
}

void Plugin::rethrowFailure() {
    if (keptFailure != nullptr) {
        std::rethrow_exception(std::exchange(keptFailure, nullptr));
    }
}

// The engine and the kernel are source-only services of the scope that starts the plugin, so the face of C++ finds them through the contract like any service.
Engine& Plugin::findEngine(const HaylenKernel* kernel) {
    HaylenObject found{};
    ContractGuard::Collector collector;
    const HaylenResult result = kernel->findService(kernel->self, ContractValues::toC(Engine::kService), &found, collector.getError());
    collector.check(result, Engine::kService, "findService");
    return *static_cast<Engine*>(found.self);
}

Kernel& Plugin::findKernel(const HaylenKernel* kernel) {
    HaylenObject found{};
    ContractGuard::Collector collector;
    const HaylenResult result = kernel->findService(kernel->self, ContractValues::toC(Kernel::kService), &found, collector.getError());
    collector.check(result, Kernel::kService, "findService");
    return *static_cast<Kernel*>(found.self);
}

HaylenResult Plugin::startEntry(void* self, const HaylenKernel* kernel, HaylenError* error) noexcept {
    return ContractGuard::run(error, [self, kernel] { static_cast<Plugin*>(self)->startEngine(findEngine(kernel)); });
}

void Plugin::stopEntry(void* self) noexcept {
    ContractGuard::call([self]() noexcept { static_cast<Plugin*>(self)->stopEngine(); });
}

HaylenResult Plugin::startProcessEntry(void* self, const HaylenKernel* kernel, HaylenError* error) noexcept {
    return ContractGuard::run(error, [self, kernel] { static_cast<Plugin*>(self)->startKernel(findKernel(kernel)); });
}

void Plugin::stopProcessEntry(void* self) noexcept {
    ContractGuard::call([self]() noexcept { static_cast<Plugin*>(self)->stopKernel(); });
}

// What a part registered before its start failed ends with it, so nothing calls a plugin that never started.
void Plugin::startEngine(Engine& engine) {
    startedEngine = &engine;
    enginePart.source.restart();
    try {
        keep([this, &engine] { start(engine); });
    } catch (...) {
        startedEngine = nullptr;
        enginePart.end();
        throw;
    }
}

// A failure of `stop` stays with the plugin, which the scope that stops it throws again once the stop returns.
void Plugin::stopEngine() noexcept {
    stopping = true;
    enginePart.end();
    try {
        stop(*startedEngine);
    } catch (...) {
        keptFailure = std::current_exception();
    }

    startedEngine = nullptr;
    stopping = false;
}

void Plugin::startKernel(Kernel& kernel) {
    startedKernel = &kernel;
    processPart.source.restart();
    try {
        keep([this, &kernel] { startProcess(kernel); });
    } catch (...) {
        startedKernel = nullptr;
        processPart.end();
        throw;
    }
}

void Plugin::stopKernel() noexcept {
    stopping = true;
    processPart.end();
    try {
        stopProcess(*startedKernel);
    } catch (...) {
        keptFailure = std::current_exception();
    }

    startedKernel = nullptr;
    stopping = false;
}

} // namespace haylen::core
