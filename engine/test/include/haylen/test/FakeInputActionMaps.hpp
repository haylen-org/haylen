// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `820389693ea634a7ab447cfb5096fb5aaccd9d27301f925691310de2b903623a`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/input/ActionMapsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.input.ActionMaps`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputActionMaps final : public haylen::input::ActionMapsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::input::ActionMapsClient::Devices& options)> create;
        std::function<HaylenHandle(std::uint32_t user, HaylenOwner owner)> fromUser;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<HaylenInstance(HaylenHandle map)> getInstance;
        std::function<void(HaylenHandle map)> release;
        std::function<void(HaylenHandle map, const haylen::input::ActionMapsClient::Devices& devices)> setDevices;
        std::function<haylen::input::ActionMapsClient::Devices(HaylenHandle map)> getDevices;
        std::function<void(HaylenHandle map, const haylen::core::Variant& document)> load;
        std::function<void(HaylenHandle map, std::string_view path)> loadFile;
        std::function<haylen::core::Variant(HaylenHandle map)> save;
        std::function<void(HaylenHandle map, const haylen::core::Variant& action)> define;
        std::function<haylen::core::Variant(HaylenHandle map, std::string_view action)> getDefinition;
        std::function<void(HaylenHandle map, std::string_view action)> remove;
        std::function<void(HaylenHandle map)> clear;
        std::function<void(HaylenHandle map, HaylenSink names)> getNames;
        std::function<void(HaylenHandle map, const haylen::input::ActionMapsClient::Context& context)> setContext;
        std::function<void(HaylenHandle map, std::string_view name)> removeContext;
        std::function<void(HaylenHandle map, HaylenSink contexts)> getContexts;
        std::function<void(HaylenHandle map, const haylen::input::ActionMapsClient::Directions& directions)> setDirections;
        std::function<haylen::input::ActionMapsClient::Directions(HaylenHandle map)> getDirections;
        std::function<void(HaylenHandle map, std::int32_t facing)> setFacing;
        std::function<std::int32_t(HaylenHandle map)> getFacing;
        std::function<void(HaylenHandle map)> freeze;
        std::function<void(HaylenHandle map)> thaw;
        std::function<bool(HaylenHandle map)> isFrozen;
        std::function<void(HaylenHandle map, float threshold)> setPressThreshold;
        std::function<float(HaylenHandle map)> getPressThreshold;
        std::function<haylen::input::ActionMapsClient::State(HaylenHandle map, std::string_view action)> getAction;
        std::function<void(HaylenHandle map, HaylenSink states)> readActions;
        std::function<std::uint32_t(HaylenHandle map, std::span<const HaylenString> actions)> readStepButtons;
        std::function<bool(HaylenHandle map, std::string_view action)> consumePress;
        std::function<void(HaylenHandle map, HaylenHandle playback, std::uint32_t player)> play;
        std::function<void(HaylenHandle map)> stop;
        std::function<void(HaylenHandle map, haylen::input::ActionEvent event, HaylenCallback heard, HaylenOwner owner)> listen;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::input::ActionMapsClient::Devices& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle fromUser(std::uint32_t user, HaylenOwner owner) override {
        calls.emplace_back("fromUser");
        if (answers.fromUser) {
            return answers.fromUser(user, owner);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance, owner);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle map) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(map);
        }
        return {};
    }

    void release(HaylenHandle map) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(map);
        }
    }

    void setDevices(HaylenHandle map, const haylen::input::ActionMapsClient::Devices& devices) override {
        calls.emplace_back("setDevices");
        if (answers.setDevices) {
            answers.setDevices(map, devices);
        }
    }

    [[nodiscard]] haylen::input::ActionMapsClient::Devices getDevices(HaylenHandle map) override {
        calls.emplace_back("getDevices");
        if (answers.getDevices) {
            return answers.getDevices(map);
        }
        return {};
    }

    void load(HaylenHandle map, const haylen::core::Variant& document) override {
        calls.emplace_back("load");
        if (answers.load) {
            answers.load(map, document);
        }
    }

    void loadFile(HaylenHandle map, std::string_view path) override {
        calls.emplace_back("loadFile");
        if (answers.loadFile) {
            answers.loadFile(map, path);
        }
    }

    [[nodiscard]] const haylen::core::Variant& save(HaylenHandle map) override {
        calls.emplace_back("save");
        saveResult = answers.save ? answers.save(map) : haylen::core::Variant();
        return saveResult;
    }

    void define(HaylenHandle map, const haylen::core::Variant& action) override {
        calls.emplace_back("define");
        if (answers.define) {
            answers.define(map, action);
        }
    }

    [[nodiscard]] const haylen::core::Variant& getDefinition(HaylenHandle map, std::string_view action) override {
        calls.emplace_back("getDefinition");
        getDefinitionResult = answers.getDefinition ? answers.getDefinition(map, action) : haylen::core::Variant();
        return getDefinitionResult;
    }

    void remove(HaylenHandle map, std::string_view action) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(map, action);
        }
    }

    void clear(HaylenHandle map) override {
        calls.emplace_back("clear");
        if (answers.clear) {
            answers.clear(map);
        }
    }

    void getNames(HaylenHandle map, HaylenSink names) override {
        calls.emplace_back("getNames");
        if (answers.getNames) {
            answers.getNames(map, names);
        }
    }

    void setContext(HaylenHandle map, const haylen::input::ActionMapsClient::Context& context) override {
        calls.emplace_back("setContext");
        if (answers.setContext) {
            answers.setContext(map, context);
        }
    }

    void removeContext(HaylenHandle map, std::string_view name) override {
        calls.emplace_back("removeContext");
        if (answers.removeContext) {
            answers.removeContext(map, name);
        }
    }

    void getContexts(HaylenHandle map, HaylenSink contexts) override {
        calls.emplace_back("getContexts");
        if (answers.getContexts) {
            answers.getContexts(map, contexts);
        }
    }

    void setDirections(HaylenHandle map, const haylen::input::ActionMapsClient::Directions& directions) override {
        calls.emplace_back("setDirections");
        if (answers.setDirections) {
            answers.setDirections(map, directions);
        }
    }

    [[nodiscard]] haylen::input::ActionMapsClient::Directions getDirections(HaylenHandle map) override {
        calls.emplace_back("getDirections");
        if (answers.getDirections) {
            return answers.getDirections(map);
        }
        return {};
    }

    void setFacing(HaylenHandle map, std::int32_t facing) override {
        calls.emplace_back("setFacing");
        if (answers.setFacing) {
            answers.setFacing(map, facing);
        }
    }

    [[nodiscard]] std::int32_t getFacing(HaylenHandle map) override {
        calls.emplace_back("getFacing");
        if (answers.getFacing) {
            return answers.getFacing(map);
        }
        return {};
    }

    void freeze(HaylenHandle map) override {
        calls.emplace_back("freeze");
        if (answers.freeze) {
            answers.freeze(map);
        }
    }

    void thaw(HaylenHandle map) override {
        calls.emplace_back("thaw");
        if (answers.thaw) {
            answers.thaw(map);
        }
    }

    [[nodiscard]] bool isFrozen(HaylenHandle map) override {
        calls.emplace_back("isFrozen");
        if (answers.isFrozen) {
            return answers.isFrozen(map);
        }
        return {};
    }

    void setPressThreshold(HaylenHandle map, float threshold) override {
        calls.emplace_back("setPressThreshold");
        if (answers.setPressThreshold) {
            answers.setPressThreshold(map, threshold);
        }
    }

    [[nodiscard]] float getPressThreshold(HaylenHandle map) override {
        calls.emplace_back("getPressThreshold");
        if (answers.getPressThreshold) {
            return answers.getPressThreshold(map);
        }
        return {};
    }

    [[nodiscard]] haylen::input::ActionMapsClient::State getAction(HaylenHandle map, std::string_view action) override {
        calls.emplace_back("getAction");
        if (answers.getAction) {
            return answers.getAction(map, action);
        }
        return {};
    }

    void readActions(HaylenHandle map, HaylenSink states) override {
        calls.emplace_back("readActions");
        if (answers.readActions) {
            answers.readActions(map, states);
        }
    }

    [[nodiscard]] std::uint32_t readStepButtons(HaylenHandle map, std::span<const HaylenString> actions) override {
        calls.emplace_back("readStepButtons");
        if (answers.readStepButtons) {
            return answers.readStepButtons(map, actions);
        }
        return {};
    }

    [[nodiscard]] bool consumePress(HaylenHandle map, std::string_view action) override {
        calls.emplace_back("consumePress");
        if (answers.consumePress) {
            return answers.consumePress(map, action);
        }
        return {};
    }

    void play(HaylenHandle map, HaylenHandle playback, std::uint32_t player) override {
        calls.emplace_back("play");
        if (answers.play) {
            answers.play(map, playback, player);
        }
    }

    void stop(HaylenHandle map) override {
        calls.emplace_back("stop");
        if (answers.stop) {
            answers.stop(map);
        }
    }

    void listen(HaylenHandle map, haylen::input::ActionEvent event, HaylenCallback heard, HaylenOwner owner) override {
        calls.emplace_back("listen");
        if (answers.listen) {
            answers.listen(map, event, heard, owner);
            return;
        }
        haylen::core::ContractCallback(heard).release();
    }

  private:
    haylen::core::Variant saveResult;
    haylen::core::Variant getDefinitionResult;
};

} // namespace haylen::test
