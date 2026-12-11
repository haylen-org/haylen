#pragma once

#include <string_view>

#include "haylen/gpu/Surface.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/DisplaysClient.hpp"
#include "haylen/platform/DisplaysProvider.hpp"
#include "haylen/platform/Event.hpp"

namespace haylen::platform {

// The provider of `haylen.platform.Displays`, through which a plugin of any language adds the displays it shows the app on to `Displays`.
class DisplaysService final : public DisplaysProvider {
  public:
    void add(const DisplaysClient::Description& description) override;
    void update(const DisplaysClient::Description& description) override;
    void setPresence(std::string_view id, DisplaysClient::Presence presence) override;
    void postInput(std::string_view id, const DisplaysClient::Input& input) override;
    void remove(std::string_view id) noexcept override;

  private:
    [[nodiscard]] static Display toDisplay(const DisplaysClient::Description& description);
    [[nodiscard]] static gpu::Surface toSurface(const DisplaysClient::Description& description);
    [[nodiscard]] static Event toEvent(const DisplaysClient::Input& input);
    [[nodiscard]] static Event::ScrollPhase toPhase(DisplaysClient::ScrollPhase phase) noexcept;
    static void requireProvided(std::string_view id);
};

} // namespace haylen::platform
