#include "haylen/core/Plugin.hpp"

#include <utility>

#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::core {

void Plugin::start(Engine&) {}

void Plugin::stop(Engine&) {}

void Plugin::startProcess(Kernel&) {}

void Plugin::stopProcess(Kernel&) {}

void Plugin::event(Engine&, const platform::Event&) {}

bool Plugin::isCapturingBack() const {
    return false;
}

bool Plugin::isFrameComplete() const {
    return true;
}

bool Plugin::isAnimating() const {
    return false;
}

void Plugin::packageChanged(Engine&, std::span<const std::string>) {}

void Plugin::describe(PluginDefinition& definition) {
    define(definition);
    definition.setEntries({.self = this, .start = &Plugin::startEntry, .stop = &Plugin::stopEntry, .startProcess = &Plugin::startProcessEntry, .stopProcess = &Plugin::stopProcessEntry});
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

void Plugin::startEngine(Engine& engine) {
    startedEngine = &engine;
    keep([this, &engine] { start(engine); });
}

// A failure of `stop` stays with the plugin, which the scope that stops it throws again once the stop returns.
void Plugin::stopEngine() noexcept {
    Engine& stopping = *std::exchange(startedEngine, nullptr);
    try {
        stop(stopping);
    } catch (...) {
        keptFailure = std::current_exception();
    }
}

void Plugin::startKernel(Kernel& kernel) {
    startedKernel = &kernel;
    keep([this, &kernel] { startProcess(kernel); });
}

void Plugin::stopKernel() noexcept {
    Kernel& stopping = *std::exchange(startedKernel, nullptr);
    try {
        stopProcess(stopping);
    } catch (...) {
        keptFailure = std::current_exception();
    }
}

} // namespace haylen::core
