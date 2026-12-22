// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `7e70897077f4243077dc5c5a6b431547bfb67975fe6c625a04441e105b675efc`.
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
};

} // namespace haylen::test
