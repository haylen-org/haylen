#pragma once

#include "haylen/audio/Mixer.hpp"
#include "ui/Page.hpp"

namespace marble {

// The volumes of the music and of the sounds, which the engine keeps between the runs of the app.
class SettingsPage final : public Page {
  public:
    explicit SettingsPage(haylen::core::Engine& owner) noexcept : Page(owner) {}

  protected:
    [[nodiscard]] haylen::core::Json makeTree() override;
    bool press(std::string_view id) override;
    void change(std::string_view id) override;

  private:
    [[nodiscard]] haylen::core::Json makeSlider(std::string_view id, std::string_view icon, haylen::audio::Mixer::BusId bus) const;
    [[nodiscard]] haylen::audio::Mixer& getMixer() const;
};

} // namespace marble
