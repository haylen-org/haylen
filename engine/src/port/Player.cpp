#include "haylen/port/Player.hpp"

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "platform/CrashReportsService.hpp"
#include "platform/Player.hpp"
#include "platform/Process.hpp"
#include "port/PortHost.hpp"

namespace haylen::port {

// A port starts its process in the order of every platform, so it checks the processor and reports native crashes too, through the handlers of its system interface.
void Player::installServices(Services services) {
    const platform::Process::Runtime runtime{.name = "port", .capabilities = {&platform::CrashReportsService::install}, .createServices = [&services] { return std::move(services); }};
    if (const std::optional<std::string_view> missing = platform::Process::start(runtime)) {
        throw std::runtime_error(std::string(*missing));
    }
}

bool Player::launchProcess(core::Kernel::Phase phase) {
    return platform::Player::launchProcess(phase);
}

void Player::shutdownProcess() noexcept {
    platform::Player::shutdownProcess();
}

void Player::create(int argc, char* argv[], std::unique_ptr<Host> host) {
    platform::Player::create(argc, argv, std::make_unique<PortHost>(std::move(host)));
}

const std::vector<gpu::Device::Api>& Player::getGraphicsApis() noexcept {
    return platform::Player::getGraphicsApis();
}

void Player::initialize() {
    platform::Player::initialize();
}

void Player::frame(double seconds) {
    platform::Player::frame(seconds);
}

void Player::cleanup() {
    platform::Player::cleanup();
}

void Player::handleEvent(const platform::Event& event) {
    platform::Player::handleEvent(event);
}

void Player::postEvent(platform::Event event) {
    platform::Player::postEvent(std::move(event));
}

gpu::Device* Player::getGpuDevice() noexcept {
    return platform::Player::getGpuDevice();
}

int Player::getExitStatus() noexcept {
    return platform::Player::getExitStatus();
}

} // namespace haylen::port
