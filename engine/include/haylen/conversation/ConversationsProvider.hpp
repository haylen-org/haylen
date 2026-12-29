// The command "haylen engine contract" generates this file from `engine/contract/conversation.json`, and the digest of the rest of the file is `9f9217c210d21cd18ebbf6bbe0b6ca17519976200437db7ec0ebf0a9acfdd7eb`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/conversation/ConversationsClient.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::conversation {

// The base of an implementation of `haylen.conversation.Conversations`, whose object fills the table of the contract with the functions of the class.
class ConversationsProvider {
  public:
    virtual ~ConversationsProvider() = default;

    ConversationsProvider(const ConversationsProvider&) = delete;
    ConversationsProvider& operator=(const ConversationsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ConversationsClient getClient() noexcept {
        return ConversationsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ConversationsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ConversationsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ConversationsClient getInner() const noexcept {
        return ConversationsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(std::string_view document, std::string_view node, HaylenOwner owner, const ConversationsClient::Options& options) = 0;
    [[nodiscard]] virtual HaylenHandle restore(std::string_view document, std::string_view saved, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle walk) = 0;
    [[nodiscard]] virtual ConversationsClient::Line getLine(HaylenHandle walk) = 0;
    virtual void getChoices(HaylenHandle walk, HaylenSink choices) = 0;
    [[nodiscard]] virtual bool isFinished(HaylenHandle walk) = 0;
    [[nodiscard]] virtual std::string_view getNodeName(HaylenHandle walk) = 0;
    [[nodiscard]] virtual std::int64_t getVisits(HaylenHandle walk, std::string_view node) = 0;
    virtual void advance(HaylenHandle walk) = 0;
    virtual void choose(HaylenHandle walk, std::uint32_t place) = 0;
    [[nodiscard]] virtual bool refreshChoices(HaylenHandle walk) = 0;
    [[nodiscard]] virtual const haylen::core::Variant& getVariable(HaylenHandle walk, std::string_view name) = 0;
    virtual void setVariable(HaylenHandle walk, std::string_view name, const haylen::core::Variant& value) = 0;
    virtual void takeCommands(HaylenHandle walk, HaylenSink commands) = 0;
    [[nodiscard]] virtual std::string_view save(HaylenHandle walk) = 0;

  protected:
    ConversationsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenString document, HaylenString node, HaylenOwner owner, const HaylenConversationConversationsOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConversationsClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_CONVERSATION_CONVERSATIONS_OPTIONS_TYPE, "haylen.conversation.Conversations.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ConversationsProvider*>(self)->getKnownChains(), ConversationsClient::kName, "create");
            *result = static_cast<ConversationsProvider*>(self)->create(haylen::core::ContractValues::fromC(document), haylen::core::ContractValues::fromC(node), owner, ConversationsClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult restoreEntry(void* self, HaylenString document, HaylenString saved, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConversationsClient::kName, "restore", {}}, [&] { *result = static_cast<ConversationsProvider*>(self)->restore(haylen::core::ContractValues::fromC(document), haylen::core::ContractValues::fromC(saved), owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle walk, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConversationsClient::kName, "release", {}}, [&] { static_cast<ConversationsProvider*>(self)->release(walk); });
    }

    static HaylenResult getLineEntry(void* self, HaylenHandle walk, HaylenConversationConversationsLine* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConversationsClient::kName, "getLine", {}}, [&] { *result = ConversationsClient::Line::toC(static_cast<ConversationsProvider*>(self)->getLine(walk)); });
    }

    static HaylenResult getChoicesEntry(void* self, HaylenHandle walk, HaylenSink choices, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConversationsClient::kName, "getChoices", {}}, [&] { static_cast<ConversationsProvider*>(self)->getChoices(walk, choices); });
    }

    static HaylenResult isFinishedEntry(void* self, HaylenHandle walk, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConversationsClient::kName, "isFinished", {}}, [&] { *result = static_cast<ConversationsProvider*>(self)->isFinished(walk); });
    }

    static HaylenResult getNodeNameEntry(void* self, HaylenHandle walk, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConversationsClient::kName, "getNodeName", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<ConversationsProvider*>(self)->getNodeName(walk)); });
    }

    static HaylenResult getVisitsEntry(void* self, HaylenHandle walk, HaylenString node, int64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConversationsClient::kName, "getVisits", {}}, [&] { *result = static_cast<ConversationsProvider*>(self)->getVisits(walk, haylen::core::ContractValues::fromC(node)); });
    }

    static HaylenResult advanceEntry(void* self, HaylenHandle walk, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConversationsClient::kName, "advance", {}}, [&] { static_cast<ConversationsProvider*>(self)->advance(walk); });
    }

    static HaylenResult chooseEntry(void* self, HaylenHandle walk, uint32_t place, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConversationsClient::kName, "choose", {}}, [&] { static_cast<ConversationsProvider*>(self)->choose(walk, place); });
    }

    static HaylenResult refreshChoicesEntry(void* self, HaylenHandle walk, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConversationsClient::kName, "refreshChoices", {}}, [&] { *result = static_cast<ConversationsProvider*>(self)->refreshChoices(walk); });
    }

    static HaylenResult getVariableEntry(void* self, HaylenHandle walk, HaylenString name, HaylenVariant* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConversationsClient::kName, "getVariable", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<ConversationsProvider*>(self)->getVariable(walk, haylen::core::ContractValues::fromC(name))); });
    }

    static HaylenResult setVariableEntry(void* self, HaylenHandle walk, HaylenString name, HaylenVariant value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConversationsClient::kName, "setVariable", {}}, [&] { static_cast<ConversationsProvider*>(self)->setVariable(walk, haylen::core::ContractValues::fromC(name), haylen::core::ContractValues::fromC(value)); });
    }

    static HaylenResult takeCommandsEntry(void* self, HaylenHandle walk, HaylenSink commands, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConversationsClient::kName, "takeCommands", {}}, [&] { static_cast<ConversationsProvider*>(self)->takeCommands(walk, commands); });
    }

    static HaylenResult saveEntry(void* self, HaylenHandle walk, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ConversationsClient::kName, "save", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<ConversationsProvider*>(self)->save(walk)); });
    }

    [[nodiscard]] static const HaylenConversationConversationsTable& getTable() noexcept {
        static constexpr HaylenConversationConversationsTable table{.create = &ConversationsProvider::createEntry, .restore = &ConversationsProvider::restoreEntry, .release = &ConversationsProvider::releaseEntry, .getLine = &ConversationsProvider::getLineEntry, .getChoices = &ConversationsProvider::getChoicesEntry, .isFinished = &ConversationsProvider::isFinishedEntry, .getNodeName = &ConversationsProvider::getNodeNameEntry, .getVisits = &ConversationsProvider::getVisitsEntry, .advance = &ConversationsProvider::advanceEntry, .choose = &ConversationsProvider::chooseEntry, .refreshChoices = &ConversationsProvider::refreshChoicesEntry, .getVariable = &ConversationsProvider::getVariableEntry, .setVariable = &ConversationsProvider::setVariableEntry, .takeCommands = &ConversationsProvider::takeCommandsEntry, .save = &ConversationsProvider::saveEntry};
        return table;
    }
};

} // namespace haylen::conversation
