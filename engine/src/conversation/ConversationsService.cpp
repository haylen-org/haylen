#include "conversation/ConversationsService.hpp"

#include <format>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "core/VariantJson.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/conversation/Conversation.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::conversation {

HaylenHandle ConversationsService::create(std::string_view document, std::string_view node, HaylenOwner owner, const ConversationsClient::Options& options) {
    std::shared_ptr<const Conversation> conversation = read(document);
    const core::Json values = options.variables.isNil() ? core::Json::object() : toJson(options.variables);
    if (!values.is_object()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The variables of a walk through a conversation are a map of their values by their names.");
    }

    auto state = std::make_shared<ConversationState>(std::move(conversation), extensions, values, options.seed);
    try {
        state->start(node);
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    return add(std::move(state), owner);
}

HaylenHandle ConversationsService::restore(std::string_view document, std::string_view saved, HaylenOwner owner) {
    std::shared_ptr<const Conversation> conversation = read(document);
    try {
        const core::Json state = core::JsonReader::parseSubject(saved, "saved walk through a conversation");
        return add(ConversationState::restore(std::move(conversation), extensions, state), owner);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void ConversationsService::release(HaylenHandle walk) {
    static_cast<void>(find(walk));
    walks.erase(walk);
}

ConversationsClient::Line ConversationsService::getLine(HaylenHandle walk) {
    const std::optional<ConversationState::Line>& line = find(walk).state->getLine();
    tags.clear();
    if (!line) {
        return {};
    }

    for (const std::string& tag : line->tags) {
        tags.push_back(core::ContractValues::toC(tag));
    }

    return {.speaker = line->speaker, .text = line->text, .tags = tags, .next = nullptr};
}

void ConversationsService::getChoices(HaylenHandle walk, HaylenSink choices) {
    for (const ConversationState::Choice& choice : find(walk).state->getChoices()) {
        const HaylenConversationConversationsChoice item = ConversationsClient::Choice::toC({.text = choice.text, .next = nullptr});
        choices.write(choices.user, &item);
    }
}

bool ConversationsService::isFinished(HaylenHandle walk) {
    return find(walk).state->isFinished();
}

std::string_view ConversationsService::getNodeName(HaylenHandle walk) {
    return find(walk).state->getNodeName();
}

std::int64_t ConversationsService::getVisits(HaylenHandle walk, std::string_view node) {
    return find(walk).state->getVisits(node);
}

// The functions and the steps of plugins that a walk runs may release the walk, so the call keeps its state until it returns.
void ConversationsService::advance(HaylenHandle walk) {
    const std::shared_ptr<ConversationState> state = find(walk).state;
    if (state->isFinished()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The walk through the conversation finished, so it has no line to go on from.");
    }

    if (!state->getChoices().empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The walk through the conversation offers choices, so it goes on with \"choose\".");
    }

    try {
        state->advance();
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void ConversationsService::choose(HaylenHandle walk, std::uint32_t place) {
    const std::shared_ptr<ConversationState> state = find(walk).state;
    const std::size_t count = state->getChoices().size();
    if (place >= count) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The walk through the conversation offers {} choices, so it has no choice at the place {}.", count, place));
    }

    try {
        state->choose(place);
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

bool ConversationsService::refreshChoices(HaylenHandle walk) {
    const std::shared_ptr<ConversationState> state = find(walk).state;
    try {
        return state->refreshChoices();
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

const core::Variant& ConversationsService::getVariable(HaylenHandle walk, std::string_view name) {
    const core::Json& variables = find(walk).state->getVariables();
    const auto found = variables.find(std::string(name));
    variable = found == variables.end() ? core::Variant() : core::VariantJson::fromJson(*found);
    return variable;
}

void ConversationsService::setVariable(HaylenHandle walk, std::string_view name, const core::Variant& value) {
    ConversationState& state = *find(walk).state;
    state.setVariable(std::string(name), toJson(value));
}

void ConversationsService::takeCommands(HaylenHandle walk, HaylenSink commands) {
    Walk& found = find(walk);
    found.state->deliverCommands();
    const std::vector<ConversationState::Command> taken = std::exchange(found.commands, {});
    for (const ConversationState::Command& command : taken) {
        const ConversationsClient::Command published{.name = command.name, .arguments = core::VariantJson::fromJson(command.arguments), .next = nullptr};
        const HaylenConversationConversationsCommand item = ConversationsClient::Command::toC(published);
        commands.write(commands.user, &item);
    }
}

std::string_view ConversationsService::save(HaylenHandle walk) {
    lastSave = find(walk).state->save().dump();
    return lastSave;
}

std::shared_ptr<const Conversation> ConversationsService::read(std::string_view document) {
    try {
        const core::Json parsed = core::JsonReader::parseSubject(document, kSubject);
        return std::make_shared<const Conversation>(Conversation::parse(core::JsonReader::fromSubject(parsed, std::string(kSubject))));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

// The walks whose owners ended leave with every new one, so the handles never pile up.
HaylenHandle ConversationsService::add(std::shared_ptr<ConversationState> state, HaylenOwner owner) {
    std::erase_if(walks, [](const auto& entry) { return entry.second->owner.isEnded(); });
    auto walk = std::make_unique<Walk>(Walk{.state = std::move(state), .owner = engine->getKernel().getLifetimes().toLifetime(owner), .commands = {}});
    Walk& added = *walk;

    // The walk holds the state, so the listener never outlives what it writes into.
    // clang-format off
    added.state->commanded.connect([&added](std::string_view name, const core::Json& arguments) {
        added.commands.push_back({.name = std::string(name), .arguments = arguments});
    });
    // clang-format on

    const HaylenHandle handle = next++;
    walks.emplace(handle, std::move(walk));
    return handle;
}

ConversationsService::Walk& ConversationsService::find(HaylenHandle walk) {
    const auto found = walks.find(walk);
    if (found == walks.end() || found->second->owner.isEnded()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The walk {} through a conversation was released or its owner ended.", walk));
    }

    return *found->second;
}

core::Json ConversationsService::toJson(const core::Variant& value) {
    try {
        return core::VariantJson::toJson(value);
    } catch (const std::invalid_argument&) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A variable of a conversation holds a boolean, a number, a text, a vector, a color, a list, a map or null, not an object of the app.");
    }
}

} // namespace haylen::conversation
