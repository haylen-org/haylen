// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `037d169591326fd2661854c33d771bab78a25ba469e1cbf18307793ea5bccbf2`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/animation/StateGraphPlayersProvider.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace haylen::test {

// A fake of the service `haylen.animation.StateGraphPlayers`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimationStateGraphPlayers final : public haylen::animation::StateGraphPlayersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::animation::StateGraphPlayersClient::Options& options)> create;
        std::function<void(HaylenHandle player, std::string_view name, const haylen::core::Variant& value)> setParameter;
        std::function<haylen::core::Variant(HaylenHandle player, std::string_view name)> getParameter;
        std::function<void(HaylenHandle player, std::string_view name)> trigger;
        std::function<void(HaylenHandle player, float deltaSeconds)> update;
        std::function<void(HaylenHandle player, std::string_view state)> enter;
        std::function<void(HaylenHandle player, std::string_view state)> travel;
        std::function<haylen::animation::StateGraphPlayersClient::State(HaylenHandle player)> getState;
        std::function<void(HaylenHandle player, haylen::animation::StateGraphPlayersClient::Event event, HaylenCallback heard, HaylenOwner owner)> listen;
        std::function<HaylenInstance(HaylenHandle player)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle player)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::animation::StateGraphPlayersClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void setParameter(HaylenHandle player, std::string_view name, const haylen::core::Variant& value) override {
        calls.emplace_back("setParameter");
        if (answers.setParameter) {
            answers.setParameter(player, name, value);
        }
    }

    [[nodiscard]] const haylen::core::Variant& getParameter(HaylenHandle player, std::string_view name) override {
        calls.emplace_back("getParameter");
        getParameterResult = answers.getParameter ? answers.getParameter(player, name) : haylen::core::Variant();
        return getParameterResult;
    }

    void trigger(HaylenHandle player, std::string_view name) override {
        calls.emplace_back("trigger");
        if (answers.trigger) {
            answers.trigger(player, name);
        }
    }

    void update(HaylenHandle player, float deltaSeconds) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(player, deltaSeconds);
        }
    }

    void enter(HaylenHandle player, std::string_view state) override {
        calls.emplace_back("enter");
        if (answers.enter) {
            answers.enter(player, state);
        }
    }

    void travel(HaylenHandle player, std::string_view state) override {
        calls.emplace_back("travel");
        if (answers.travel) {
            answers.travel(player, state);
        }
    }

    [[nodiscard]] haylen::animation::StateGraphPlayersClient::State getState(HaylenHandle player) override {
        calls.emplace_back("getState");
        if (answers.getState) {
            return answers.getState(player);
        }
        return {};
    }

    void listen(HaylenHandle player, haylen::animation::StateGraphPlayersClient::Event event, HaylenCallback heard, HaylenOwner owner) override {
        calls.emplace_back("listen");
        if (answers.listen) {
            answers.listen(player, event, heard, owner);
            return;
        }
        haylen::core::ContractCallback(heard).release();
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle player) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(player);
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

    void release(HaylenHandle player) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(player);
        }
    }

  private:
    haylen::core::Variant getParameterResult;
};

} // namespace haylen::test
