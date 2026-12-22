#include "haylen/conversation/Conversation.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace haylen::conversation {

// The names come first, so steps and choices reach nodes that the document lists after them.
Conversation Conversation::parse(const core::JsonReader& document) {
    document.requireObject({"variables", "nodes"});
    const core::JsonReader byName = document.at("nodes");
    byName.requireObject();
    if (byName.size() == 0) {
        byName.fail("at least one node by name");
    }

    Conversation conversation;
    if (const std::optional<core::JsonReader> declared = document.find("variables")) {
        conversation.variables = declared->requireObject().getValue();
    }

    for (const auto& [name, node] : byName.getValue().items()) {
        conversation.indices.emplace(name, conversation.nodes.size());
        conversation.nodes.push_back({.name = name, .steps = {}, .choices = {}, .next = std::nullopt});
    }

    for (Node& node : conversation.nodes) {
        const core::JsonReader value = byName.at(node.name);
        value.requireObject(kNodeKeys);

        if (const std::optional<core::JsonReader> steps = value.find("steps")) {
            steps->requireList();
            for (std::size_t index = 0; index < steps->size(); ++index) {
                node.steps.push_back(conversation.readStep(steps->item(index)));
            }
        }

        if (const std::optional<core::JsonReader> choices = value.find("choices")) {
            choices->requireList();
            for (std::size_t index = 0; index < choices->size(); ++index) {
                node.choices.push_back(conversation.readChoice(choices->item(index)));
            }
        }

        node.next = conversation.findTarget(value, "next");
    }

    return conversation;
}

Conversation::Step Conversation::readStep(const core::JsonReader& value) const {
    value.requireObject();
    Step step;
    step.condition = readCondition(value);

    if (const std::optional<core::JsonReader> text = value.find("text")) {
        value.requireObject(kLineKeys);
        step.kind = Step::Kind::Line;
        step.texts = readTexts(*text);
        value.readInto("speaker", step.speaker);
        if (const std::optional<core::JsonReader> tags = value.find("tags")) {
            tags->requireList();
            for (std::size_t index = 0; index < tags->size(); ++index) {
                step.tags.push_back(tags->item(index).readText());
            }
        }

        return step;
    }

    if (const std::optional<core::JsonReader> command = value.find("command")) {
        value.requireObject(kCommandKeys);
        step.kind = Step::Kind::Command;
        step.command = command->readText();
        if (step.command.empty()) {
            command->fail("the name of a command");
        }

        const std::optional<core::JsonReader> arguments = value.find("arguments");
        step.arguments = arguments ? arguments->getValue() : core::Json::object();
        return step;
    }

    if (const std::optional<core::JsonReader> set = value.find("set")) {
        value.requireObject(kSetKeys);
        step.kind = Step::Kind::Set;
        set->requireObject();
        for (const auto& [name, item] : set->getValue().items()) {
            step.assignments.emplace_back(name, readAssignment(set->at(name)));
        }

        return step;
    }

    if (value.find("jump")) {
        value.requireObject(kJumpKeys);
        step.kind = Step::Kind::Jump;
        step.target = readTarget(value.at("jump"));
        return step;
    }

    // A step of a kind that a plugin adds holds the key of the kind, which has a dot inside it, beside an optional condition.
    for (const auto& [key, item] : value.getValue().items()) {
        if (key != "if" && key.find('.') != std::string::npos && value.size() == (step.condition ? 2U : 1U)) {
            step.kind = Step::Kind::Added;
            step.type = key;
            step.arguments = item;
            return step;
        }
    }

    value.failBecause("has none of \"text\", \"command\", \"set\" and \"jump\", nor the key of a kind of step that a plugin adds, such as \"camera.shot\".");
}

// A line shows one text, or one that a seeded generator picks from a list.
std::vector<std::string> Conversation::readTexts(const core::JsonReader& text) {
    if (text.getValue().is_string()) {
        return {text.readText()};
    }

    if (!text.isList() || text.size() == 0) {
        text.fail("a text or a list of texts to pick from");
    }

    std::vector<std::string> texts;
    texts.reserve(text.size());
    for (std::size_t index = 0; index < text.size(); ++index) {
        texts.push_back(text.item(index).readText());
    }

    return texts;
}

Expression Conversation::readAssignment(const core::JsonReader& assigned) {
    const core::Json& value = assigned.getValue();
    if (!value.is_string() && !value.is_number() && !value.is_boolean()) {
        assigned.fail("an expression, a number or a boolean");
    }

    try {
        return Expression::parse(value.is_string() ? value.get<std::string>() : value.dump());
    } catch (const std::invalid_argument& error) {
        assigned.failBecause(std::string("is an expression that cannot be read. ") + error.what());
    }
}

Conversation::Choice Conversation::readChoice(const core::JsonReader& value) const {
    value.requireObject(kChoiceKeys);
    Choice choice{.text = value.at("text").readText(), .condition = readCondition(value), .next = findTarget(value, "next"), .once = false};
    value.readInto("once", choice.once);
    return choice;
}

// A target that is null leads nowhere, as a missing one does.
std::optional<std::size_t> Conversation::findTarget(const core::JsonReader& value, std::string_view key) const {
    const std::optional<core::JsonReader> target = value.find(key);
    if (!target || target->getValue().is_null()) {
        return std::nullopt;
    }

    return readTarget(*target);
}

std::size_t Conversation::readTarget(const core::JsonReader& value) const {
    const std::string name = value.readText();
    const auto found = indices.find(name);
    if (found == indices.end()) {
        value.failBecause("leads to the node \"" + name + "\", which the conversation does not have.");
    }

    return found->second;
}

std::optional<Expression> Conversation::readCondition(const core::JsonReader& value) {
    const std::optional<core::JsonReader> condition = value.find("if");
    if (!condition) {
        return std::nullopt;
    }

    const std::string text = condition->readText();
    try {
        return Expression::parse(text);
    } catch (const std::invalid_argument& error) {
        condition->failBecause(std::string("is an expression that cannot be read. ") + error.what());
    }
}

std::optional<std::size_t> Conversation::findNode(std::string_view name) const {
    const auto found = indices.find(std::string(name));
    return found == indices.end() ? std::nullopt : std::optional<std::size_t>(found->second);
}

std::vector<std::string> Conversation::getTexts() const {
    std::vector<std::string> texts;
    std::unordered_set<std::string> seen;
    // clang-format off
    const auto keep = [&texts, &seen](const std::string& text) {
        if (seen.insert(text).second) {
            texts.push_back(text);
        }
    };
    // clang-format on
    for (const Node& node : nodes) {
        for (const Step& step : node.steps) {
            std::ranges::for_each(step.texts, keep);
        }

        for (const Choice& choice : node.choices) {
            keep(choice.text);
        }
    }

    return texts;
}

} // namespace haylen::conversation
