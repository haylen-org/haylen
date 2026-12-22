// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `6e60b41e6ea08555804a75eda2c2f4db547e6fec6de51edea85a5d949e5a718f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/PluginParametersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.PluginParameters`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCorePluginParameters final : public haylen::core::PluginParametersProvider {
  public:
    struct Answers {
        std::function<haylen::core::Variant(std::string_view plugin)> get;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] const haylen::core::Variant& get(std::string_view plugin) override {
        calls.emplace_back("get");
        getResult = answers.get ? answers.get(plugin) : haylen::core::Variant();
        return getResult;
    }

  private:
    haylen::core::Variant getResult;
};

} // namespace haylen::test
