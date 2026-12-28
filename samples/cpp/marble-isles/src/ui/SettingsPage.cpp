#include "ui/SettingsPage.hpp"

#include <format>
#include <memory>

#include "app/Sounds.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/ui/Presentation.hpp"
#include "ui/Nodes.hpp"

namespace marble {

using haylen::audio::Mixer;
using haylen::core::Json;

Json SettingsPage::makeTree() {
    const Json title = Nodes::label(Nodes::text("settings.title"), "title");
    const Json done = Nodes::with(Nodes::button("done", "settings.done", "primary"), {{"autofocus", true}});
    return Nodes::card(460, 18, {title, makeSlider("music", "music", Mixer::kMusic), makeSlider("sounds", "sound", Mixer::kSfx), done});
}

Json SettingsPage::makeSlider(std::string_view id, std::string_view icon, Mixer::BusId bus) const {
    const Json slider{{"kind", "slider"}, {"id", id}, {"value", getMixer().getBusVolume(bus)}, {"min", 0}, {"max", 1}, {"step", 0.1}, {"grow", 1}, {"accessibilityLabel", Nodes::text(std::format("settings.{}", id))}};
    return Nodes::with(Nodes::row(14, {Nodes::icon(icon, 52), slider}), {{"align", "stretch"}});
}

bool SettingsPage::press(std::string_view id) {
    if (id != "done") {
        return false;
    }

    getPresentation()->dismiss();
    return true;
}

void SettingsPage::change(std::string_view id) {
    const float volume = getGui()->getProperties(id)->at("value").get<float>();
    getMixer().setBusVolume(id == "music" ? Mixer::kMusic : Mixer::kSfx, volume);
    if (id == "sounds") {
        getEngine().getService<Sounds>().play(Sounds::Cue::Coin);
    }
}

Mixer& SettingsPage::getMixer() const {
    return getEngine().getService<haylen::audio::Audio>().getMixer();
}

} // namespace marble
