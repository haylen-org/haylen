// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `af4359a0ce059ce1eeca7da5fc8e39f6097f234d17334d6bb99f8bd3c13b09a2`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/nodes/ComponentTypeProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.nodes.ComponentType`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNodesComponentType final : public haylen::nodes::ComponentTypeProvider {
  public:
    struct Answers {
        std::function<HaylenInstance(const haylen::nodes::ComponentTypeClient::Component& options)> create;
        std::function<void(HaylenInstance component)> destroy;
        std::function<void(haylen::nodes::Phase phase, const haylen::nodes::ComponentTypeClient::Batch& batch)> run;
        std::function<bool(std::span<const HaylenInstance> components)> isAnimating;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenInstance create(const haylen::nodes::ComponentTypeClient::Component& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(options);
        }
        return {};
    }

    void destroy(HaylenInstance component) noexcept override {
        calls.emplace_back("destroy");
        if (answers.destroy) {
            answers.destroy(component);
            return;
        }
        haylen::nodes::ComponentTypeProvider::destroy(component);
    }

    void run(haylen::nodes::Phase phase, const haylen::nodes::ComponentTypeClient::Batch& batch) override {
        calls.emplace_back("run");
        if (answers.run) {
            answers.run(phase, batch);
            return;
        }
        haylen::nodes::ComponentTypeProvider::run(phase, batch);
    }

    [[nodiscard]] bool isAnimating(std::span<const HaylenInstance> components) noexcept override {
        calls.emplace_back("isAnimating");
        if (answers.isAnimating) {
            return answers.isAnimating(components);
        }
        return haylen::nodes::ComponentTypeProvider::isAnimating(components);
    }
};

} // namespace haylen::test
