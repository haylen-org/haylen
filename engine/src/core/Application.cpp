#include "haylen/core/Application.hpp"

namespace haylen::core {

void Application::configurePlugins(PluginSet&) {}

void Application::configure(AppConfig&) {}

void Application::prepareDevelopment(platform::DevelopmentSession&) {}

void Application::stop(Engine&) {}

} // namespace haylen::core
