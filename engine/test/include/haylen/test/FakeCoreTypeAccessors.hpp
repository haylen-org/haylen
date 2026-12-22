// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `ee45acf714827311006c5876f29087ad5f602875caa8d6ea418d8257f55e2303`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/TypeAccessorsProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.core.TypeAccessors`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreTypeAccessors final : public haylen::core::TypeAccessorsProvider {
  public:
    struct Answers {
        std::function<haylen::core::Variant(HaylenInstance target, std::uint32_t property)> read;
        std::function<void(HaylenInstance target, std::uint32_t property, const haylen::core::Variant& value)> write;
        std::function<haylen::core::Variant(HaylenInstance target, std::uint32_t method, std::span<const HaylenVariant> arguments)> invoke;
        std::function<bool(HaylenInstance target)> isValid;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] const haylen::core::Variant& read(HaylenInstance target, std::uint32_t property) override {
        calls.emplace_back("read");
        readResult = answers.read ? answers.read(target, property) : haylen::core::Variant();
        return readResult;
    }

    void write(HaylenInstance target, std::uint32_t property, const haylen::core::Variant& value) override {
        calls.emplace_back("write");
        if (answers.write) {
            answers.write(target, property, value);
        }
    }

    [[nodiscard]] const haylen::core::Variant& invoke(HaylenInstance target, std::uint32_t method, std::span<const HaylenVariant> arguments) override {
        calls.emplace_back("invoke");
        invokeResult = answers.invoke ? answers.invoke(target, method, arguments) : haylen::core::Variant();
        return invokeResult;
    }

    [[nodiscard]] bool isValid(HaylenInstance target) noexcept override {
        calls.emplace_back("isValid");
        if (answers.isValid) {
            return answers.isValid(target);
        }
        return {};
    }

  private:
    haylen::core::Variant readResult;
    haylen::core::Variant invokeResult;
};

} // namespace haylen::test
