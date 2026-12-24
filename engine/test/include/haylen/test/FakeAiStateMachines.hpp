// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `42cd5746a926ded12f58ecf765ff1dbe64b134f11139e089294da776a43bde86`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ai/StateMachinesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ai.StateMachines`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAiStateMachines final : public haylen::ai::StateMachinesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::ai::StateMachinesClient::Options& options)> create;
        std::function<void(HaylenHandle machine)> release;
        std::function<void(HaylenHandle machine, std::string_view name, haylen::ai::MachineStateClient state)> addState;
        std::function<void(HaylenHandle machine, std::string_view name)> change;
        std::function<void(HaylenHandle machine, float deltaSeconds)> update;
        std::function<std::string_view(HaylenHandle machine)> getCurrent;
        std::function<std::string_view(HaylenHandle machine)> getPrevious;
        std::function<double(HaylenHandle machine)> getElapsed;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::ai::StateMachinesClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void release(HaylenHandle machine) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(machine);
        }
    }

    void addState(HaylenHandle machine, std::string_view name, haylen::ai::MachineStateClient state) override {
        calls.emplace_back("addState");
        if (answers.addState) {
            answers.addState(machine, name, state);
        }
    }

    void change(HaylenHandle machine, std::string_view name) override {
        calls.emplace_back("change");
        if (answers.change) {
            answers.change(machine, name);
        }
    }

    void update(HaylenHandle machine, float deltaSeconds) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(machine, deltaSeconds);
        }
    }

    [[nodiscard]] std::string_view getCurrent(HaylenHandle machine) override {
        calls.emplace_back("getCurrent");
        if (answers.getCurrent) {
            return answers.getCurrent(machine);
        }
        return {};
    }

    [[nodiscard]] std::string_view getPrevious(HaylenHandle machine) override {
        calls.emplace_back("getPrevious");
        if (answers.getPrevious) {
            return answers.getPrevious(machine);
        }
        return {};
    }

    [[nodiscard]] double getElapsed(HaylenHandle machine) override {
        calls.emplace_back("getElapsed");
        if (answers.getElapsed) {
            return answers.getElapsed(machine);
        }
        return {};
    }
};

} // namespace haylen::test
