#pragma once

#include <string>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Owners.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/DisplaysClient.hpp"
#include "haylen/platform/DisplaysProvider.hpp"
#include "haylen/platform/Event.hpp"

namespace haylen::platform {

class ProvidedDisplays;

// The provider of `haylen.platform.Displays`, through which a plugin of any language adds the displays it shows the app on to the provided displays of the process.
class DisplaysService final : public DisplaysProvider {
  public:
    DisplaysService(ProvidedDisplays& provided, core::Owners known) noexcept : plugins(provided), owners(known) {}

    [[nodiscard]] HaylenHandle add(const DisplaysClient::Description& description, HaylenOwner owner) override;
    void update(HaylenHandle display, const DisplaysClient::Description& description) override;
    void setPresence(HaylenHandle display, DisplaysClient::Presence presence) override;
    void postInput(HaylenHandle display, const DisplaysClient::Input& input) override;
    void remove(HaylenHandle display) override;

  private:
    [[nodiscard]] static Display toDisplay(const DisplaysClient::Description& description);
    [[nodiscard]] static gpu::Surface toSurface(const DisplaysClient::Description& description);
    [[nodiscard]] static Event toEvent(const DisplaysClient::Input& input);
    [[nodiscard]] static Event::ScrollPhase toPhase(DisplaysClient::ScrollPhase phase) noexcept;
    [[nodiscard]] const std::string& requireId(HaylenHandle display) const;

    ProvidedDisplays& plugins;
    core::Owners owners;
};

} // namespace haylen::platform
