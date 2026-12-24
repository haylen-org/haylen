#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/3d/lighting/LightProfile3D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::lighting3d {

class LightProfile3DTest : public ::testing::Test {
  protected:
    // The vertical angle of a row and the horizontal angle of a column of the grid, where a sample holds the photometry of the file without a blend.
    static constexpr float kRow21 = math::Math::kPi * 21.0F / 63.0F;
    static constexpr float kColumnStep = math::Math::kPi / 8.0F;

    // The text of an IES file with its first line, its line of counts and factors after `TILT=NONE`, and its angles and candela values.
    [[nodiscard]] static std::string file(std::string_view version, std::string_view counts, std::string_view photometry) {
        return std::string(version) + "\n[TEST] Haylen\n[MANUFAC] Haylen\nTILT=NONE\n" + std::string(counts) + "\n" + std::string(photometry) + "\n";
    }

    // The message of the error that reading a text raises.
    [[nodiscard]] static std::string failure(const std::string& text) {
        try {
            static_cast<void>(LightProfile3D::fromIes(text, "lamps/test.ies"));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        ADD_FAILURE() << "The text read as a profile.";
        return {};
    }
};

// A file of type C that is the same all around keeps its candela along its vertical angles, scaled by its multiplier and its ballast factors, and every sample is a share of the brightest one.
TEST_F(LightProfile3DTest, ReadsTheCandelaOfARoundFileOfTypeC) {
    const LightProfile3D profile = LightProfile3D::fromIes(file("IESNA:LM-63-2002", "1 1000 2 5 1 1 2 0 0 0\n0.5 1 100", "0 45 90 135 180\n0\n800 600 200 50 0"), "lamps/desk.ies");

    EXPECT_FLOAT_EQ(profile.getPeakIntensity(), 800.0F);
    EXPECT_FLOAT_EQ(profile.sample(0.0F, 0.0F), 1.0F);
    EXPECT_NEAR(profile.sample(kRow21, 0.0F), (600.0F - (400.0F / 3.0F)) / 800.0F, 1e-5F);
    EXPECT_NEAR(profile.sample(kRow21, 5.0F * kColumnStep), profile.sample(kRow21, 0.0F), 1e-6F);
    EXPECT_FLOAT_EQ(profile.sample(math::Math::kPi, 0.0F), 0.0F);
}

// A file of type C that gives a quarter of the turn mirrors it at 90 and 180 degrees, and the horizontal angles between its columns blend.
TEST_F(LightProfile3DTest, MirrorsAQuarterOfTheTurnOfTypeC) {
    const LightProfile3D profile = LightProfile3D::fromIes(file("IESNA:LM-63-1995", "1 1000 1 3 2 1 2 0 0 0\n1 1 100", "0 90 180\n0 90\n1000 500 0\n1000 100 0"), "lamps/wall.ies");

    const float along = 1.0F - (500.0F / 1000.0F * 2.0F / 3.0F);
    const float across = 1.0F - (900.0F / 1000.0F * 2.0F / 3.0F);
    EXPECT_NEAR(profile.sample(kRow21, 0.0F), along, 1e-5F);
    EXPECT_NEAR(profile.sample(kRow21, 4.0F * kColumnStep), across, 1e-5F);
    EXPECT_NEAR(profile.sample(kRow21, 8.0F * kColumnStep), along, 1e-5F);
    EXPECT_NEAR(profile.sample(kRow21, 12.0F * kColumnStep), across, 1e-5F);
    EXPECT_NEAR(profile.sample(kRow21, 2.0F * kColumnStep), (along + across) / 2.0F, 1e-5F);
}

// A file of type B measures its angles from the direction of the light around its width axis and lights only the half of the sphere in front of it, and a file of LM-63-2019 gives the type of its generation where the earlier versions scale by the ballast lamp factor.
TEST_F(LightProfile3DTest, ReadsTheFrontOfAFileOfTypeB) {
    const LightProfile3D profile = LightProfile3D::fromIes(file("IES:LM-63-2019", "1 1000 1 3 3 2 2 0 0 0\n1 1.10000 100", "-90 0 90\n-90 0 90\n0 250 0\n400 1000 400\n0 250 0"), "lamps/flood.ies");

    EXPECT_FLOAT_EQ(profile.getPeakIntensity(), 1000.0F);
    EXPECT_FLOAT_EQ(profile.sample(0.0F, 0.0F), 1.0F);
    EXPECT_NEAR(profile.sample(kRow21, 4.0F * kColumnStep), 0.6F, 1e-5F);
    EXPECT_FLOAT_EQ(profile.sample(math::Math::kPi, 0.0F), 0.0F);
}

// Copies of a profile share its grid and are equal, while two readings of one text are two profiles.
TEST_F(LightProfile3DTest, ComparesByTheGridItShares) {
    const std::string text = file("IESNA:LM-63-2002", "1 1000 1 2 1 1 2 0 0 0\n1 1 100", "0 90\n0\n100 50");
    const LightProfile3D profile = LightProfile3D::fromIes(text, "lamps/a.ies");
    const LightProfile3D copy = profile;

    EXPECT_EQ(copy, profile);
    EXPECT_NE(LightProfile3D::fromIes(text, "lamps/a.ies"), profile);
    EXPECT_EQ(profile.getSamples().size(), LightProfile3D::kSampleCount);
}

// A text that is no IES file that Haylen reads fails with a sentence that names the file and what is wrong, before it holds more than its bounds.
TEST_F(LightProfile3DTest, RefusesTextsThatAreNoIesFile) {
    EXPECT_EQ(failure("IESNA:LM-63-2002\n1 1000 1"), "The IES file \"lamps/test.ies\" has no line \"TILT=\", which every IES file of LM-63 holds before its photometry.");
    EXPECT_EQ(failure(file("IESNA:LM-63-2002", "1 1000 1 3 1 3 2 0 0 0\n1 1 100", "0 45 90\n0\n1 1 1")), "The IES file \"lamps/test.ies\" gives the photometry of type A, which Haylen does not read, so export it with the photometry of type C.");
    EXPECT_EQ(failure(file("IESNA:LM-63-2002", "1 1000 1 3 1 4 2 0 0 0\n1 1 100", "0 45 90\n0\n1 1 1")), "The IES file \"lamps/test.ies\" names no type of photometry of LM-63.");
    EXPECT_EQ(failure(file("IESNA:LM-63-2002", "1 1000 1 3 1 1 2 0 0 0\n1 1 100", "0 90 45\n0\n1 1 1")), "The IES file \"lamps/test.ies\" gives vertical angles that do not grow from 0 to 180 degrees.");
    EXPECT_EQ(failure(file("IESNA:LM-63-2002", "1 1000 1 2 2 1 2 0 0 0\n1 1 100", "0 90\n10 50\n1 1 1 1")), "The IES file \"lamps/test.ies\" gives horizontal angles from 10 to 50 degrees, while LM-63 takes 0, 0 to 90, 0 to 180, 90 to 270 or 0 to 360.");
    EXPECT_EQ(failure(file("IESNA:LM-63-2002", "1 1000 1 2 1 1 2 0 0 0\n1 1 100", "0 90\n0\n1 -1")), "The IES file \"lamps/test.ies\" gives a candela value that is not a finite number of 0 or more.");
    EXPECT_EQ(failure(file("IESNA:LM-63-2002", "1 1000 1e20 2 1 1 2 0 0 0\n1 1 100", "0 90\n0\n1e30 1")), "The IES file \"lamps/test.ies\" gives a candela value that is not a finite number of 0 or more.");
    EXPECT_EQ(failure(file("IESNA:LM-63-2002", "1 1000 -1 2 1 1 2 0 0 0\n1 1 100", "0 90\n0\n1 1")), "The IES file \"lamps/test.ies\" gives a candela multiplier or a ballast factor that is not a finite number of 0 or more.");
    EXPECT_EQ(failure(file("IESNA:LM-63-2002", "1 1000 1 2 1 1 2 0 0 0\n1 1 100", "0 90\n0\n0 0")), "The IES file \"lamps/test.ies\" sends no light along any direction.");
    EXPECT_EQ(failure(file("IESNA:LM-63-2002", "1 1000 1 2 1 1 2 0 0 0\n1 1 100", "0 90\n0\n1")), "The IES file \"lamps/test.ies\" ends before its candela values.");
    EXPECT_EQ(failure(file("IESNA:LM-63-2002", "1 1000 1 1.5 1 1 2 0 0 0\n1 1 100", "0\n0\n1")), "The IES file \"lamps/test.ies\" gives a count of vertical angles that is not a whole number from 1 to 4096.");
    EXPECT_EQ(failure(file("IESNA:LM-63-2002", "1 1000 1 4096 4096 1 2 0 0 0\n1 1 100", "0")), "The IES file \"lamps/test.ies\" holds 16777216 candela values, more than the 1048576 that Haylen reads.");
    EXPECT_EQ(failure(file("IESNA:LM-63-2002", "1 1000 x", "")), "The IES file \"lamps/test.ies\" gives no number for its candela multiplier.");
}

} // namespace haylen::lighting3d
