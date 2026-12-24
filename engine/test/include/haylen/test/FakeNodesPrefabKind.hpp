// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `91258cd35234a07690b28ab1a522aaa8f6f4d3acb8c35c037c7ca76dc07c9190`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/nodes/PrefabKindProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.nodes.PrefabKind`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNodesPrefabKind final : public haylen::nodes::PrefabKindProvider {
  public:
    struct Answers {
        std::function<void(const haylen::core::Variant& options)> check;
        std::function<std::uint32_t(const haylen::nodes::PrefabKindClient::Source& source)> getDimension;
        std::function<std::uint64_t(const haylen::nodes::PrefabKindClient::Source& source, const haylen::nodes::PrefabKindClient::Target& target)> build;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void check(const haylen::core::Variant& options) override {
        calls.emplace_back("check");
        if (answers.check) {
            answers.check(options);
        }
    }

    [[nodiscard]] std::uint32_t getDimension(const haylen::nodes::PrefabKindClient::Source& source) override {
        calls.emplace_back("getDimension");
        if (answers.getDimension) {
            return answers.getDimension(source);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t build(const haylen::nodes::PrefabKindClient::Source& source, const haylen::nodes::PrefabKindClient::Target& target) override {
        calls.emplace_back("build");
        if (answers.build) {
            return answers.build(source, target);
        }
        return {};
    }
};

} // namespace haylen::test
