// The command "haylen engine contract" generates this file from `engine/contract/conversation.json`, and the digest of the rest of the file is `472e8ea6ff3187d8769989b1ebeca0c206e6c6c149eba22522c31eccbe398f9f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/conversation/ConversationsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.conversation.Conversations`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeConversationConversations final : public haylen::conversation::ConversationsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view document, std::string_view node, HaylenOwner owner, const haylen::conversation::ConversationsClient::Options& options)> create;
        std::function<HaylenHandle(std::string_view document, std::string_view saved, HaylenOwner owner)> restore;
        std::function<void(HaylenHandle walk)> release;
        std::function<haylen::conversation::ConversationsClient::Line(HaylenHandle walk)> getLine;
        std::function<void(HaylenHandle walk, HaylenSink choices)> getChoices;
        std::function<bool(HaylenHandle walk)> isFinished;
        std::function<std::string_view(HaylenHandle walk)> getNodeName;
        std::function<std::int64_t(HaylenHandle walk, std::string_view node)> getVisits;
        std::function<void(HaylenHandle walk)> advance;
        std::function<void(HaylenHandle walk, std::uint32_t place)> choose;
        std::function<bool(HaylenHandle walk)> refreshChoices;
        std::function<haylen::core::Variant(HaylenHandle walk, std::string_view name)> getVariable;
        std::function<void(HaylenHandle walk, std::string_view name, const haylen::core::Variant& value)> setVariable;
        std::function<void(HaylenHandle walk, HaylenSink commands)> takeCommands;
        std::function<std::string_view(HaylenHandle walk)> save;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(std::string_view document, std::string_view node, HaylenOwner owner, const haylen::conversation::ConversationsClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(document, node, owner, options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle restore(std::string_view document, std::string_view saved, HaylenOwner owner) override {
        calls.emplace_back("restore");
        if (answers.restore) {
            return answers.restore(document, saved, owner);
        }
        return {};
    }

    void release(HaylenHandle walk) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(walk);
        }
    }

    [[nodiscard]] haylen::conversation::ConversationsClient::Line getLine(HaylenHandle walk) override {
        calls.emplace_back("getLine");
        if (answers.getLine) {
            return answers.getLine(walk);
        }
        return {};
    }

    void getChoices(HaylenHandle walk, HaylenSink choices) override {
        calls.emplace_back("getChoices");
        if (answers.getChoices) {
            answers.getChoices(walk, choices);
        }
    }

    [[nodiscard]] bool isFinished(HaylenHandle walk) override {
        calls.emplace_back("isFinished");
        if (answers.isFinished) {
            return answers.isFinished(walk);
        }
        return {};
    }

    [[nodiscard]] std::string_view getNodeName(HaylenHandle walk) override {
        calls.emplace_back("getNodeName");
        if (answers.getNodeName) {
            return answers.getNodeName(walk);
        }
        return {};
    }

    [[nodiscard]] std::int64_t getVisits(HaylenHandle walk, std::string_view node) override {
        calls.emplace_back("getVisits");
        if (answers.getVisits) {
            return answers.getVisits(walk, node);
        }
        return {};
    }

    void advance(HaylenHandle walk) override {
        calls.emplace_back("advance");
        if (answers.advance) {
            answers.advance(walk);
        }
    }

    void choose(HaylenHandle walk, std::uint32_t place) override {
        calls.emplace_back("choose");
        if (answers.choose) {
            answers.choose(walk, place);
        }
    }

    [[nodiscard]] bool refreshChoices(HaylenHandle walk) override {
        calls.emplace_back("refreshChoices");
        if (answers.refreshChoices) {
            return answers.refreshChoices(walk);
        }
        return {};
    }

    [[nodiscard]] const haylen::core::Variant& getVariable(HaylenHandle walk, std::string_view name) override {
        calls.emplace_back("getVariable");
        getVariableResult = answers.getVariable ? answers.getVariable(walk, name) : haylen::core::Variant();
        return getVariableResult;
    }

    void setVariable(HaylenHandle walk, std::string_view name, const haylen::core::Variant& value) override {
        calls.emplace_back("setVariable");
        if (answers.setVariable) {
            answers.setVariable(walk, name, value);
        }
    }

    void takeCommands(HaylenHandle walk, HaylenSink commands) override {
        calls.emplace_back("takeCommands");
        if (answers.takeCommands) {
            answers.takeCommands(walk, commands);
        }
    }

    [[nodiscard]] std::string_view save(HaylenHandle walk) override {
        calls.emplace_back("save");
        if (answers.save) {
            return answers.save(walk);
        }
        return {};
    }

  private:
    haylen::core::Variant getVariableResult;
};

} // namespace haylen::test
