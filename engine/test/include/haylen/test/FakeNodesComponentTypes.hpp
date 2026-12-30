// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `15e216475700b130e7acb6ae53b66eba5dc4ebb3bd7faa7ad46e511d65833b0b`.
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
        std::function<void(HaylenSink types)> listTypes;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view name, const haylen::nodes::ComponentTypesClient::Description& description, haylen::nodes::ComponentTypeClient component, HaylenOwner owner) override {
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

    void listTypes(HaylenSink types) override {
        calls.emplace_back("listTypes");
        if (answers.listTypes) {
            answers.listTypes(types);
            return;
        }
        haylen::nodes::ComponentTypesProvider::listTypes(types);
    }
};

} // namespace haylen::test
