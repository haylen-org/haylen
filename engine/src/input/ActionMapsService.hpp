#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/OwnedEntries.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/input/ActionEvent.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMapsClient.hpp"
#include "haylen/input/ActionMapsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::input {

class ActionMaps;
class PlaybacksService;

// The provider of `haylen.input.ActionMaps`, which gives plugins the default map of the app under the handle 0 and keeps the maps that they make or share by their handles, until they are released or their owners end.
class ActionMapsService final : public ActionMapsProvider {
  public:
    ActionMapsService(ActionMaps& container, const PlaybacksService& source) noexcept : maps(container), playbacks(source) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, and registers the type of the maps, once it starts the plugin.
    void start(core::Engine& owner);

    // Lets go of every map once the plugin stops.
    void stop() {
        entries.clear();
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const ActionMapsClient::Devices& options) override;
    [[nodiscard]] HaylenHandle fromUser(std::uint32_t user, HaylenOwner owner) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle map) override;
    void release(HaylenHandle map) override;
    void setDevices(HaylenHandle map, const ActionMapsClient::Devices& devices) override;
    [[nodiscard]] ActionMapsClient::Devices getDevices(HaylenHandle map) override;
    void load(HaylenHandle map, const core::Variant& document) override;
    void loadFile(HaylenHandle map, std::string_view path) override;
    [[nodiscard]] const core::Variant& save(HaylenHandle map) override;
    void define(HaylenHandle map, const core::Variant& action) override;
    [[nodiscard]] const core::Variant& getDefinition(HaylenHandle map, std::string_view action) override;
    void remove(HaylenHandle map, std::string_view action) override;
    void clear(HaylenHandle map) override;
    void getNames(HaylenHandle map, HaylenSink names) override;
    void setContext(HaylenHandle map, const ActionMapsClient::Context& context) override;
    void removeContext(HaylenHandle map, std::string_view name) override;
    void getContexts(HaylenHandle map, HaylenSink contexts) override;
    void setDirections(HaylenHandle map, const ActionMapsClient::Directions& directions) override;
    [[nodiscard]] ActionMapsClient::Directions getDirections(HaylenHandle map) override;
    void setFacing(HaylenHandle map, std::int32_t facing) override;
    [[nodiscard]] std::int32_t getFacing(HaylenHandle map) override;
    void freeze(HaylenHandle map) override;
    void thaw(HaylenHandle map) override;
    [[nodiscard]] bool isFrozen(HaylenHandle map) override;
    void setPressThreshold(HaylenHandle map, float threshold) override;
    [[nodiscard]] float getPressThreshold(HaylenHandle map) override;
    [[nodiscard]] ActionMapsClient::State getAction(HaylenHandle map, std::string_view action) override;
    void readActions(HaylenHandle map, HaylenSink states) override;
    [[nodiscard]] std::uint32_t readStepButtons(HaylenHandle map, std::span<const HaylenString> actions) override;
    [[nodiscard]] bool consumePress(HaylenHandle map, std::string_view action) override;
    void play(HaylenHandle map, HaylenHandle playback, std::uint32_t player) override;
    void stop(HaylenHandle map) override;
    void listen(HaylenHandle map, ActionEvent event, HaylenCallback heard, HaylenOwner owner) override;

  private:
    // The most actions whose state fits in the number of a step.
    static constexpr std::size_t kMaxButtons = 32;

    // Returns the map of the handle, the default one for 0. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released.
    [[nodiscard]] ActionMap& require(HaylenHandle map) const;

    [[nodiscard]] static ActionMap::Devices toDevices(const ActionMapsClient::Devices& devices);
    [[nodiscard]] static ActionMapsClient::State toState(const ActionMap::Reading& reading) noexcept;

    ActionMaps& maps;
    const PlaybacksService& playbacks;
    core::Engine* engine = nullptr;
    std::uint32_t type = 0;

    // The last document that the service handed out, which the caller borrows until its next call.
    core::Variant answer;
    core::OwnedEntries<std::shared_ptr<ActionMap>> entries{[](const std::shared_ptr<ActionMap>&) {}};
};

} // namespace haylen::input
