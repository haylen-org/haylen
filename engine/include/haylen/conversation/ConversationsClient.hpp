// The command "haylen engine contract" generates this file from `engine/contract/conversation.json`, and the digest of the rest of the file is `f3d9c871e3d3f749339278abb9df0e8101c9d99dbb079da8f5342c71a8b4ef51`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenConversation.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::conversation {

// The client of the service `haylen.conversation.Conversations`, which calls the table of its provider. The walks through conversations, each one read from the text of a `.conversation` document and ended by `release` or the end of its owner.
class ConversationsClient final {
  public:
    // How a walk starts.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_CONVERSATION_CONVERSATIONS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.conversation.Conversations.Options";

        haylen::core::Variant variables{};
        std::uint64_t seed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenConversationConversationsOptions toC(const Options& value) {
            HaylenConversationConversationsOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.variables = haylen::core::ContractValues::toC(value.variables);
            result.seed = value.seed;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenConversationConversationsOptions& value) {
            Options result;
            result.variables = haylen::core::ContractValues::fromC(value.variables);
            result.seed = value.seed;
            result.next = value.header.next;
            return result;
        }
    };

    // The line that a walk shows.
    struct Line {
        static constexpr std::uint64_t kType = HAYLEN_CONVERSATION_CONVERSATIONS_LINE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.conversation.Conversations.Line";

        std::string_view speaker{};
        std::string_view text{};
        std::span<const HaylenString> tags{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenConversationConversationsLine toC(const Line& value) noexcept {
            HaylenConversationConversationsLine result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.speaker = haylen::core::ContractValues::toC(value.speaker);
            result.text = haylen::core::ContractValues::toC(value.text);
            result.tags = value.tags.data();
            result.tagsCount = value.tags.size();
            return result;
        }
        [[nodiscard]] static Line fromC(const HaylenConversationConversationsLine& value) noexcept {
            Line result;
            result.speaker = haylen::core::ContractValues::fromC(value.speaker);
            result.text = haylen::core::ContractValues::fromC(value.text);
            result.tags = value.tagsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.tags, value.tagsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // A choice that a walk offers.
    struct Choice {
        static constexpr std::uint64_t kType = HAYLEN_CONVERSATION_CONVERSATIONS_CHOICE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.conversation.Conversations.Choice";

        std::string_view text{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenConversationConversationsChoice toC(const Choice& value) noexcept {
            HaylenConversationConversationsChoice result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.text = haylen::core::ContractValues::toC(value.text);
            return result;
        }
        [[nodiscard]] static Choice fromC(const HaylenConversationConversationsChoice& value) noexcept {
            Choice result;
            result.text = haylen::core::ContractValues::fromC(value.text);
            result.next = value.header.next;
            return result;
        }
    };

    // A command of the app that a walk ran.
    struct Command {
        static constexpr std::uint64_t kType = HAYLEN_CONVERSATION_CONVERSATIONS_COMMAND_TYPE;
        static constexpr std::string_view kTypeName = "haylen.conversation.Conversations.Command";

        std::string_view name{};
        haylen::core::Variant arguments{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenConversationConversationsCommand toC(const Command& value) {
            HaylenConversationConversationsCommand result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.arguments = haylen::core::ContractValues::toC(value.arguments);
            return result;
        }
        [[nodiscard]] static Command fromC(const HaylenConversationConversationsCommand& value) {
            Command result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.arguments = haylen::core::ContractValues::fromC(value.arguments);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.conversation.Conversations";

    ConversationsClient() = default;
    explicit ConversationsClient(HaylenObject object) noexcept : table(static_cast<const HaylenConversationConversationsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(std::string_view document, std::string_view node, HaylenOwner owner, const ConversationsClient::Options& options) const {
        const HaylenConversationConversationsOptions optionsValue = ConversationsClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, haylen::core::ContractValues::toC(document), haylen::core::ContractValues::toC(node), owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    [[nodiscard]] HaylenHandle restore(std::string_view document, std::string_view saved, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->restore(self, haylen::core::ContractValues::toC(document), haylen::core::ContractValues::toC(saved), owner, &result, failure.getError());
        failure.check(code, kName, "restore");
        return result;
    }

    void release(HaylenHandle walk) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, walk, failure.getError());
        failure.check(code, kName, "release");
    }

    [[nodiscard]] ConversationsClient::Line getLine(HaylenHandle walk) const {
        HaylenConversationConversationsLine result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getLine(self, walk, &result, failure.getError());
        failure.check(code, kName, "getLine");
        return ConversationsClient::Line::fromC(result);
    }

    void getChoices(HaylenHandle walk, HaylenSink choices) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getChoices(self, walk, choices, failure.getError());
        failure.check(code, kName, "getChoices");
    }

    [[nodiscard]] bool isFinished(HaylenHandle walk) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->isFinished(self, walk, &result, failure.getError());
        failure.check(code, kName, "isFinished");
        return result;
    }

    [[nodiscard]] std::string_view getNodeName(HaylenHandle walk) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getNodeName(self, walk, &result, failure.getError());
        failure.check(code, kName, "getNodeName");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] std::int64_t getVisits(HaylenHandle walk, std::string_view node) const {
        int64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getVisits(self, walk, haylen::core::ContractValues::toC(node), &result, failure.getError());
        failure.check(code, kName, "getVisits");
        return result;
    }

    void advance(HaylenHandle walk) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->advance(self, walk, failure.getError());
        failure.check(code, kName, "advance");
    }

    void choose(HaylenHandle walk, std::uint32_t place) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->choose(self, walk, place, failure.getError());
        failure.check(code, kName, "choose");
    }

    [[nodiscard]] bool refreshChoices(HaylenHandle walk) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->refreshChoices(self, walk, &result, failure.getError());
        failure.check(code, kName, "refreshChoices");
        return result;
    }

    [[nodiscard]] haylen::core::Variant getVariable(HaylenHandle walk, std::string_view name) const {
        HaylenVariant result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getVariable(self, walk, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "getVariable");
        return haylen::core::ContractValues::fromC(result);
    }

    void setVariable(HaylenHandle walk, std::string_view name, const haylen::core::Variant& value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setVariable(self, walk, haylen::core::ContractValues::toC(name), haylen::core::ContractValues::toC(value), failure.getError());
        failure.check(code, kName, "setVariable");
    }

    void takeCommands(HaylenHandle walk, HaylenSink commands) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->takeCommands(self, walk, commands, failure.getError());
        failure.check(code, kName, "takeCommands");
    }

    [[nodiscard]] std::string_view save(HaylenHandle walk) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->save(self, walk, &result, failure.getError());
        failure.check(code, kName, "save");
        return haylen::core::ContractValues::fromC(result);
    }

  private:
    const HaylenConversationConversationsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::conversation
