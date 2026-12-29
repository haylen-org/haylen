#pragma once

#include <map>
#include <string>
#include <string_view>

#include "haylen/core/AppConfigProvider.hpp"

namespace haylen::core {

struct AppConfig;

// The provider of `haylen.core.AppConfig`, which hands plugins their settings and the sections of `haylen.json` that they read as the JSON text that the engine wrote of each when the app started.
class AppConfigService final : public AppConfigProvider {
  public:
    explicit AppConfigService(const AppConfig& config);

    [[nodiscard]] std::string_view getSettings(std::string_view plugin) noexcept override;
    [[nodiscard]] std::string_view getSection(std::string_view name) noexcept override;

  private:
    using Texts = std::map<std::string, std::string, std::less<>>;

    [[nodiscard]] static std::string_view find(const Texts& texts, std::string_view name) noexcept;

    Texts settings;
    Texts sections;
};

} // namespace haylen::core
