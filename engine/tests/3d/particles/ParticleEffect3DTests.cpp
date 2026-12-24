#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/particles/ParticleEffect3D.hpp"
#include "haylen/3d/particles/ParticleSystem3D.hpp"

namespace haylen::particles3d {

// The `.particles3d` files: what their overrides keep and the mistakes that they are refused for.
class ParticleEffect3DTest : public ::testing::Test {
  protected:
    static constexpr std::string_view kSmoke = R"({"rate": 5, "turbulence": {"strength": 2, "frequency": 3}, "light": {"radius": 7}})";

    // Reads the text as the file `fire.particles3d` beside `smoke.particles3d` and `loop.particles3d`, whose effect names itself.
    [[nodiscard]] static ParticleEffect3D parse(std::string_view text) {
        // clang-format off
        const ParticleEffect3D::Reader read = [](const std::string& path) {
            const std::string_view found = path == "effects/smoke.particles3d" ? kSmoke : R"({"subEmitters": [{"effect": "loop.particles3d"}]})";
            return std::vector<std::uint8_t>(found.begin(), found.end());
        };
        const ParticleEffect3D::ShapeReader readShape = [](const ParticleEffect3D::MeshFile&, const MeshShape3D::Options&) {
            return std::shared_ptr<MeshShape3D>();
        };
        // clang-format on
        return ParticleEffect3D::parse(text, "effects/fire.particles3d", read, readShape);
    }

    // The sentence that refuses a file or the emitters it describes, or an empty text.
    [[nodiscard]] static std::string refuse(std::string_view text) {
        try {
            const ParticleSystem3D system(parse(text));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }
};

TEST_F(ParticleEffect3DTest, OverridesKeepWhatTheyLeaveOut) {
    const ParticleEffect3D effect = parse(R"({"emitters": [{"effect": "smoke.particles3d", "delay": 0.5, "overrides": {"turbulence": {"strength": 4}, "light": {"intensity": 9}}}]})");
    ASSERT_EQ(effect.parts.size(), 1U);
    const EmitterConfig3D& config = effect.parts[0].config;
    EXPECT_FLOAT_EQ(config.rate, 5.0F);
    EXPECT_FLOAT_EQ(config.delay, 0.5F);
    EXPECT_FLOAT_EQ(config.turbulence.strength, 4.0F);
    EXPECT_FLOAT_EQ(config.turbulence.frequency, 3.0F);
    ASSERT_TRUE(config.light.has_value());
    EXPECT_FLOAT_EQ(config.light->radius, 7.0F);
    EXPECT_FLOAT_EQ(config.light->intensity, 9.0F);
}

TEST_F(ParticleEffect3DTest, RefusesAMistakeWithTheKeyThatHoldsIt) {
    const std::vector<std::pair<std::string_view, std::string_view>> mistakes{
        {R"([])", "fire.particles3d"}, {R"({"speeds": 1})", "speeds"}, {R"({"emitters": []})", "emitters"}, {R"({"maxParticles": 0})", "particles"}, {R"({"lifetime": [2, 1]})", "lifetime"}, {R"({"rate": -1})", "rate"}, {R"({"shapeRotation": [0, 0, 0, 0]})", "shapeRotation"}, {R"({"bounds": {"min": [1, 0, 0], "max": [0, 1, 1]}})", "bounds"}, {R"({"bursts": [{"time": 0, "count": 1, "cycles": 60000}, {"time": 0, "count": 1, "cycles": 60000}]})", "65536"}, {R"({"subEmitters": [{"effect": "loop.particles3d"}]})", "refers to itself"}, {R"({"observers": [{"name": "hit", "condition": "collision", "below": 1, "action": "event"}]})", "below"}, {R"({"observers": [{"name": "old", "condition": "age", "above": 1, "action": "event", "sound": "pop.ogg"}]})", "sound"},
    };
    for (const auto& [text, key] : mistakes) {
        SCOPED_TRACE(text);
        EXPECT_NE(refuse(text).find(key), std::string::npos) << refuse(text);
    }

    // Each file may join few others and all of them together still name more than an effect may join.
    std::string crowd = R"({"emitters": [{"effect": "smoke.particles3d"})";
    for (int index = 0; index < 256; ++index) {
        crowd += R"(, {"effect": "smoke.particles3d"})";
    }

    EXPECT_NE(refuse(crowd + "]}").find("joins more than 256 other effects"), std::string::npos) << refuse(crowd + "]}");
}

} // namespace haylen::particles3d
