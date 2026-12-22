// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `536b9eaebce653ef4024341c109be1d8e8ad7ec4c17e142b6c135c42cea6e8be`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/ContactFilter2DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.physics2d.ContactFilter2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics2DContactFilter2D final : public haylen::physics2d::ContactFilter2DProvider {
  public:
    struct Answers {
        std::function<bool(HaylenHandle first, HaylenHandle second)> validate;
        std::function<haylen::physics2d::ContactFilter2DClient::ContactMaterial(const haylen::physics2d::ContactFilter2DClient::Contact& contact, const haylen::physics2d::ContactFilter2DClient::ContactMaterial& material)> adjust;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool validate(HaylenHandle first, HaylenHandle second) noexcept override {
        calls.emplace_back("validate");
        if (answers.validate) {
            return answers.validate(first, second);
        }
        return {};
    }

    [[nodiscard]] haylen::physics2d::ContactFilter2DClient::ContactMaterial adjust(const haylen::physics2d::ContactFilter2DClient::Contact& contact, const haylen::physics2d::ContactFilter2DClient::ContactMaterial& material) override {
        calls.emplace_back("adjust");
        if (answers.adjust) {
            return answers.adjust(contact, material);
        }
        return {};
    }
};

} // namespace haylen::test
