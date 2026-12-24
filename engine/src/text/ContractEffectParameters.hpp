#pragma once

#include <string_view>

#include "haylen/math/Color.hpp"
#include "haylen/text/Effect.hpp"
#include "haylen/text/EffectParametersProvider.hpp"

namespace haylen::text {

// The attributes of a tag of rich text, which the effect of a plugin reads through `haylen.text.EffectParameters` during its call.
class ContractEffectParameters final : public EffectParametersProvider {
  public:
    explicit ContractEffectParameters(const Effect::Parameters& attributes) noexcept : parameters(attributes) {}

    [[nodiscard]] bool has(std::string_view key) noexcept override;
    [[nodiscard]] std::string_view getText(std::string_view key) noexcept override;
    [[nodiscard]] float getNumber(std::string_view key, float byDefault) override;
    [[nodiscard]] math::Color getColor(std::string_view key, math::Color byDefault) override;

  private:
    const Effect::Parameters& parameters;
};

} // namespace haylen::text
