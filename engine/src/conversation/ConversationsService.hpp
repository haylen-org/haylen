#pragma once

#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/conversation/ConversationState.hpp"
#include "haylen/conversation/ConversationsProvider.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::conversation {

// The provider of `haylen.conversation.Conversations`, which runs the walks of plugins through conversations by their handles, with the functions and the kinds of steps of the extensions of the plugin. A walk ends once it is released or its owner ends.
class ConversationsService final : public ConversationsProvider {
  public:
    explicit ConversationsService(const Extensions& added) noexcept : extensions(added) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle create(std::string_view document, std::string_view node, HaylenOwner owner, const ConversationsClient::Options& options) override;
    [[nodiscard]] HaylenHandle restore(std::string_view document, std::string_view saved, HaylenOwner owner) override;
    void release(HaylenHandle walk) override;
    [[nodiscard]] ConversationsClient::Line getLine(HaylenHandle walk) override;
    void getChoices(HaylenHandle walk, HaylenSink choices) override;
    [[nodiscard]] bool isFinished(HaylenHandle walk) override;
    [[nodiscard]] std::string_view getNodeName(HaylenHandle walk) override;
    [[nodiscard]] std::int64_t getVisits(HaylenHandle walk, std::string_view node) override;
    void advance(HaylenHandle walk) override;
    void choose(HaylenHandle walk, std::uint32_t place) override;
    [[nodiscard]] bool refreshChoices(HaylenHandle walk) override;
    [[nodiscard]] const core::Variant& getVariable(HaylenHandle walk, std::string_view name) override;
    void setVariable(HaylenHandle walk, std::string_view name, const core::Variant& value) override;
    void takeCommands(HaylenHandle walk, HaylenSink commands) override;
    [[nodiscard]] std::string_view save(HaylenHandle walk) override;

  private:
    // A walk with the owner that ends it and the commands it ran that no call took yet.
    struct Walk {
        std::shared_ptr<ConversationState> state;
        core::Lifetime owner;
        std::vector<ConversationState::Command> commands;
    };

    // The words after `the` that name a document that a plugin hands over in the sentences of its mistakes.
    static constexpr std::string_view kSubject = "conversation document";

    // Reads the document of a conversation, and throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for one that is no conversation.
    [[nodiscard]] static std::shared_ptr<const Conversation> read(std::string_view document);

    // Keeps a walk under a new handle and gathers the commands it runs.
    [[nodiscard]] HaylenHandle add(std::shared_ptr<ConversationState> state, HaylenOwner owner);

    // Returns the walk of a handle, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released or whose owner ended.
    [[nodiscard]] Walk& find(HaylenHandle walk);

    // Turns a value of a plugin into JSON, and throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for an object of the app, which a conversation cannot hold.
    [[nodiscard]] static core::Json toJson(const core::Variant& value);

    const Extensions& extensions;
    core::Engine* engine = nullptr;
    std::map<HaylenHandle, std::unique_ptr<Walk>> walks;
    HaylenHandle next = 1;

    // What the answers of the last call point into, until the next call.
    std::vector<HaylenString> tags;
    core::Variant variable;
    std::string lastSave;
};

} // namespace haylen::conversation
