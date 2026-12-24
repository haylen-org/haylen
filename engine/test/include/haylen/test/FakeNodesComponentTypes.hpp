// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `6e0b46013883d31d445fb2b800cb9cae28dfece4c6a23351d4182d700538c842`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/nodes/ComponentTypesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.nodes.ComponentTypes`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNodesComponentTypes final : public haylen::nodes::ComponentTypesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, const haylen::nodes::ComponentTypesClient::Description& description, haylen::nodes::ComponentTypeClient component, HaylenOwner owner)> add;
        std::function<void(HaylenHandle component)> remove;
        std::function<void(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view event, const haylen::core::Variant& value)> emit;
        std::function<void(std::string_view type, HaylenSink events)> getEvents;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, const haylen::nodes::ComponentTypesClient::Description& description, haylen::nodes::ComponentTypeClient component, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, description, component, owner);
        }
        return {};
    }

    void remove(HaylenHandle component) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(component);
        }
    }

    void emit(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view event, const haylen::core::Variant& value) override {
        calls.emplace_back("emit");
        if (answers.emit) {
            answers.emit(tree, node, type, event, value);
        }
    }

    void getEvents(std::string_view type, HaylenSink events) override {
        calls.emplace_back("getEvents");
        if (answers.getEvents) {
            answers.getEvents(type, events);
        }
    }
};

} // namespace haylen::test
