// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `75836175440eb1d34e4264aaae42901fa2c21c24c89682cb1983a784572fbc75`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/input/ActionEvent.hpp"
#include "haylen/input/ActionMapsClient.hpp"

namespace haylen::input {

// The base of an implementation of `haylen.input.ActionMaps`, whose object fills the table of the contract with the functions of the class.
class ActionMapsProvider {
  public:
    virtual ~ActionMapsProvider() = default;

    ActionMapsProvider(const ActionMapsProvider&) = delete;
    ActionMapsProvider& operator=(const ActionMapsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ActionMapsClient getClient() noexcept {
        return ActionMapsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ActionMapsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ActionMapsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ActionMapsClient getInner() const noexcept {
        return ActionMapsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const ActionMapsClient::Devices& options) = 0;
    [[nodiscard]] virtual HaylenHandle fromUser(std::uint32_t user, HaylenOwner owner) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle map) = 0;
    virtual void release(HaylenHandle map) = 0;
    virtual void setDevices(HaylenHandle map, const ActionMapsClient::Devices& devices) = 0;
    [[nodiscard]] virtual ActionMapsClient::Devices getDevices(HaylenHandle map) = 0;
    virtual void load(HaylenHandle map, const haylen::core::Variant& document) = 0;
    virtual void loadFile(HaylenHandle map, std::string_view path) = 0;
    [[nodiscard]] virtual const haylen::core::Variant& save(HaylenHandle map) = 0;
    virtual void define(HaylenHandle map, const haylen::core::Variant& action) = 0;
    [[nodiscard]] virtual const haylen::core::Variant& getDefinition(HaylenHandle map, std::string_view action) = 0;
    virtual void remove(HaylenHandle map, std::string_view action) = 0;
    virtual void clear(HaylenHandle map) = 0;
    virtual void getNames(HaylenHandle map, HaylenSink names) = 0;
    virtual void setContext(HaylenHandle map, const ActionMapsClient::Context& context) = 0;
    virtual void removeContext(HaylenHandle map, std::string_view name) = 0;
    virtual void getContexts(HaylenHandle map, HaylenSink contexts) = 0;
    virtual void setDirections(HaylenHandle map, const ActionMapsClient::Directions& directions) = 0;
    [[nodiscard]] virtual ActionMapsClient::Directions getDirections(HaylenHandle map) = 0;
    virtual void setFacing(HaylenHandle map, std::int32_t facing) = 0;
    [[nodiscard]] virtual std::int32_t getFacing(HaylenHandle map) = 0;
    virtual void freeze(HaylenHandle map) = 0;
    virtual void thaw(HaylenHandle map) = 0;
    [[nodiscard]] virtual bool isFrozen(HaylenHandle map) = 0;
    virtual void setPressThreshold(HaylenHandle map, float threshold) = 0;
    [[nodiscard]] virtual float getPressThreshold(HaylenHandle map) = 0;
    [[nodiscard]] virtual ActionMapsClient::State getAction(HaylenHandle map, std::string_view action) = 0;
    virtual void readActions(HaylenHandle map, HaylenSink states) = 0;
    [[nodiscard]] virtual std::uint32_t readStepButtons(HaylenHandle map, std::span<const HaylenString> actions) = 0;
    [[nodiscard]] virtual bool consumePress(HaylenHandle map, std::string_view action) = 0;
    virtual void play(HaylenHandle map, HaylenHandle playback, std::uint32_t player) = 0;
    virtual void stop(HaylenHandle map) = 0;
    virtual void listen(HaylenHandle map, ActionEvent event, HaylenCallback heard, HaylenOwner owner) = 0;

  protected:
    ActionMapsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenInputActionMapsDevices* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_INPUT_ACTION_MAPS_DEVICES_TYPE, "haylen.input.ActionMaps.Devices"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ActionMapsProvider*>(self)->getKnownChains(), ActionMapsClient::kName, "create");
            *result = static_cast<ActionMapsProvider*>(self)->create(owner, ActionMapsClient::Devices::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult fromUserEntry(void* self, uint32_t user, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "fromUser", {}}, [&] { *result = static_cast<ActionMapsProvider*>(self)->fromUser(user, owner); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "fromInstance", {}}, [&] { *result = static_cast<ActionMapsProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle map, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "getInstance", {}}, [&] { *result = static_cast<ActionMapsProvider*>(self)->getInstance(map); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle map, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "release", {}}, [&] { static_cast<ActionMapsProvider*>(self)->release(map); });
    }

    static HaylenResult setDevicesEntry(void* self, HaylenHandle map, const HaylenInputActionMapsDevices* devices, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "setDevices", {{devices == nullptr ? nullptr : &devices->header, HAYLEN_INPUT_ACTION_MAPS_DEVICES_TYPE, "haylen.input.ActionMaps.Devices"}}}, [&] {
            haylen::core::ContractChain::requireKnown(devices->header.next, static_cast<ActionMapsProvider*>(self)->getKnownChains(), ActionMapsClient::kName, "setDevices");
            static_cast<ActionMapsProvider*>(self)->setDevices(map, ActionMapsClient::Devices::fromC(*devices));
        });
        // clang-format on
    }

    static HaylenResult getDevicesEntry(void* self, HaylenHandle map, HaylenInputActionMapsDevices* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "getDevices", {}}, [&] { *result = ActionMapsClient::Devices::toC(static_cast<ActionMapsProvider*>(self)->getDevices(map)); });
    }

    static HaylenResult loadEntry(void* self, HaylenHandle map, HaylenVariant document, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "load", {}}, [&] { static_cast<ActionMapsProvider*>(self)->load(map, haylen::core::ContractValues::fromC(document)); });
    }

    static HaylenResult loadFileEntry(void* self, HaylenHandle map, HaylenString path, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "loadFile", {}}, [&] { static_cast<ActionMapsProvider*>(self)->loadFile(map, haylen::core::ContractValues::fromC(path)); });
    }

    static HaylenResult saveEntry(void* self, HaylenHandle map, HaylenVariant* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "save", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<ActionMapsProvider*>(self)->save(map)); });
    }

    static HaylenResult defineEntry(void* self, HaylenHandle map, HaylenVariant action, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "define", {}}, [&] { static_cast<ActionMapsProvider*>(self)->define(map, haylen::core::ContractValues::fromC(action)); });
    }

    static HaylenResult getDefinitionEntry(void* self, HaylenHandle map, HaylenString action, HaylenVariant* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "getDefinition", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<ActionMapsProvider*>(self)->getDefinition(map, haylen::core::ContractValues::fromC(action))); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle map, HaylenString action, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "remove", {}}, [&] { static_cast<ActionMapsProvider*>(self)->remove(map, haylen::core::ContractValues::fromC(action)); });
    }

    static HaylenResult clearEntry(void* self, HaylenHandle map, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "clear", {}}, [&] { static_cast<ActionMapsProvider*>(self)->clear(map); });
    }

    static HaylenResult getNamesEntry(void* self, HaylenHandle map, HaylenSink names, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "getNames", {}}, [&] { static_cast<ActionMapsProvider*>(self)->getNames(map, names); });
    }

    static HaylenResult setContextEntry(void* self, HaylenHandle map, const HaylenInputActionMapsContext* context, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "setContext", {{context == nullptr ? nullptr : &context->header, HAYLEN_INPUT_ACTION_MAPS_CONTEXT_TYPE, "haylen.input.ActionMaps.Context"}}}, [&] {
            haylen::core::ContractChain::requireKnown(context->header.next, static_cast<ActionMapsProvider*>(self)->getKnownChains(), ActionMapsClient::kName, "setContext");
            static_cast<ActionMapsProvider*>(self)->setContext(map, ActionMapsClient::Context::fromC(*context));
        });
        // clang-format on
    }

    static HaylenResult removeContextEntry(void* self, HaylenHandle map, HaylenString name, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "removeContext", {}}, [&] { static_cast<ActionMapsProvider*>(self)->removeContext(map, haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult getContextsEntry(void* self, HaylenHandle map, HaylenSink contexts, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "getContexts", {}}, [&] { static_cast<ActionMapsProvider*>(self)->getContexts(map, contexts); });
    }

    static HaylenResult setDirectionsEntry(void* self, HaylenHandle map, const HaylenInputActionMapsDirections* directions, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "setDirections", {{directions == nullptr ? nullptr : &directions->header, HAYLEN_INPUT_ACTION_MAPS_DIRECTIONS_TYPE, "haylen.input.ActionMaps.Directions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(directions->header.next, static_cast<ActionMapsProvider*>(self)->getKnownChains(), ActionMapsClient::kName, "setDirections");
            static_cast<ActionMapsProvider*>(self)->setDirections(map, ActionMapsClient::Directions::fromC(*directions));
        });
        // clang-format on
    }

    static HaylenResult getDirectionsEntry(void* self, HaylenHandle map, HaylenInputActionMapsDirections* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "getDirections", {}}, [&] { *result = ActionMapsClient::Directions::toC(static_cast<ActionMapsProvider*>(self)->getDirections(map)); });
    }

    static HaylenResult setFacingEntry(void* self, HaylenHandle map, int32_t facing, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "setFacing", {}}, [&] { static_cast<ActionMapsProvider*>(self)->setFacing(map, facing); });
    }

    static HaylenResult getFacingEntry(void* self, HaylenHandle map, int32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "getFacing", {}}, [&] { *result = static_cast<ActionMapsProvider*>(self)->getFacing(map); });
    }

    static HaylenResult freezeEntry(void* self, HaylenHandle map, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "freeze", {}}, [&] { static_cast<ActionMapsProvider*>(self)->freeze(map); });
    }

    static HaylenResult thawEntry(void* self, HaylenHandle map, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "thaw", {}}, [&] { static_cast<ActionMapsProvider*>(self)->thaw(map); });
    }

    static HaylenResult isFrozenEntry(void* self, HaylenHandle map, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "isFrozen", {}}, [&] { *result = static_cast<ActionMapsProvider*>(self)->isFrozen(map); });
    }

    static HaylenResult setPressThresholdEntry(void* self, HaylenHandle map, float threshold, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "setPressThreshold", {}}, [&] { static_cast<ActionMapsProvider*>(self)->setPressThreshold(map, threshold); });
    }

    static HaylenResult getPressThresholdEntry(void* self, HaylenHandle map, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "getPressThreshold", {}}, [&] { *result = static_cast<ActionMapsProvider*>(self)->getPressThreshold(map); });
    }

    static HaylenResult getActionEntry(void* self, HaylenHandle map, HaylenString action, HaylenInputActionMapsState* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "getAction", {}}, [&] { *result = ActionMapsClient::State::toC(static_cast<ActionMapsProvider*>(self)->getAction(map, haylen::core::ContractValues::fromC(action))); });
    }

    static HaylenResult readActionsEntry(void* self, HaylenHandle map, HaylenSink states, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "readActions", {}}, [&] { static_cast<ActionMapsProvider*>(self)->readActions(map, states); });
    }

    static HaylenResult readStepButtonsEntry(void* self, HaylenHandle map, const HaylenString* actions, size_t actionsCount, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "readStepButtons", {}}, [&] { *result = static_cast<ActionMapsProvider*>(self)->readStepButtons(map, actionsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(actions, actionsCount)); });
    }

    static HaylenResult consumePressEntry(void* self, HaylenHandle map, HaylenString action, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "consumePress", {}}, [&] { *result = static_cast<ActionMapsProvider*>(self)->consumePress(map, haylen::core::ContractValues::fromC(action)); });
    }

    static HaylenResult playEntry(void* self, HaylenHandle map, HaylenHandle playback, uint32_t player, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "play", {}}, [&] { static_cast<ActionMapsProvider*>(self)->play(map, playback, player); });
    }

    static HaylenResult stopEntry(void* self, HaylenHandle map, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "stop", {}}, [&] { static_cast<ActionMapsProvider*>(self)->stop(map); });
    }

    static HaylenResult listenEntry(void* self, HaylenHandle map, uint32_t event, HaylenCallback heard, HaylenOwner owner, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ActionMapsClient::kName, "listen", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(heard);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<ActionMapsProvider*>(self)->listen(map, static_cast<ActionEvent>(event), heard, owner);
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenInputActionMapsTable& getTable() noexcept {
        static constexpr HaylenInputActionMapsTable table{.create = &ActionMapsProvider::createEntry, .fromUser = &ActionMapsProvider::fromUserEntry, .fromInstance = &ActionMapsProvider::fromInstanceEntry, .getInstance = &ActionMapsProvider::getInstanceEntry, .release = &ActionMapsProvider::releaseEntry, .setDevices = &ActionMapsProvider::setDevicesEntry, .getDevices = &ActionMapsProvider::getDevicesEntry, .load = &ActionMapsProvider::loadEntry, .loadFile = &ActionMapsProvider::loadFileEntry, .save = &ActionMapsProvider::saveEntry, .define = &ActionMapsProvider::defineEntry, .getDefinition = &ActionMapsProvider::getDefinitionEntry, .remove = &ActionMapsProvider::removeEntry, .clear = &ActionMapsProvider::clearEntry, .getNames = &ActionMapsProvider::getNamesEntry, .setContext = &ActionMapsProvider::setContextEntry, .removeContext = &ActionMapsProvider::removeContextEntry, .getContexts = &ActionMapsProvider::getContextsEntry, .setDirections = &ActionMapsProvider::setDirectionsEntry, .getDirections = &ActionMapsProvider::getDirectionsEntry, .setFacing = &ActionMapsProvider::setFacingEntry, .getFacing = &ActionMapsProvider::getFacingEntry, .freeze = &ActionMapsProvider::freezeEntry, .thaw = &ActionMapsProvider::thawEntry, .isFrozen = &ActionMapsProvider::isFrozenEntry, .setPressThreshold = &ActionMapsProvider::setPressThresholdEntry, .getPressThreshold = &ActionMapsProvider::getPressThresholdEntry, .getAction = &ActionMapsProvider::getActionEntry, .readActions = &ActionMapsProvider::readActionsEntry, .readStepButtons = &ActionMapsProvider::readStepButtonsEntry, .consumePress = &ActionMapsProvider::consumePressEntry, .play = &ActionMapsProvider::playEntry, .stop = &ActionMapsProvider::stopEntry, .listen = &ActionMapsProvider::listenEntry};
        return table;
    }
};

} // namespace haylen::input
