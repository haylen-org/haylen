// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `287df29a572d7a4ccfa39accfb71a2f472031d6c359f8f16ed338cf69364cd34`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/ContactFilter3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.physics3d.ContactFilter3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics3DContactFilter3D final : public haylen::physics3d::ContactFilter3DProvider {
  public:
    struct Answers {
        std::function<bool(HaylenHandle first, HaylenHandle second)> validate;
        std::function<haylen::physics3d::ContactFilter3DClient::ContactMaterial(const haylen::physics3d::ContactFilter3DClient::Contact& contact, const haylen::physics3d::ContactFilter3DClient::ContactMaterial& material)> adjust;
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

    [[nodiscard]] haylen::physics3d::ContactFilter3DClient::ContactMaterial adjust(const haylen::physics3d::ContactFilter3DClient::Contact& contact, const haylen::physics3d::ContactFilter3DClient::ContactMaterial& material) override {
        calls.emplace_back("adjust");
        if (answers.adjust) {
            return answers.adjust(contact, material);
        }
        return {};
    }
};

} // namespace haylen::test
