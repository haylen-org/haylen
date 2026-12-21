#include <gtest/gtest.h>

#include <functional>
#include <stdexcept>
#include <string>

#include "haylen/core/JsonReader.hpp"
#include "haylen/core/ProcessMode.hpp"

namespace haylen::core {

class JsonReaderTest : public ::testing::Test {
  protected:
    // Returns the sentence that refuses the read, or an empty text when it reads.
    [[nodiscard]] static std::string refusal(const std::function<void()>& read) {
        try {
            read();
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    const Json document = Json::parse(R"({"emitter": {"rate": 30, "life": 1.5, "tint": "#FF8800", "size": [2, 3], "mode": "pausable", "burst": true}, "layers": [{"name": "sky"}, {"name": 4}], "count": 3.0})");
    const JsonReader reader{document, "effects/fire.json"};
};

TEST_F(JsonReaderTest, ReadsTheValuesOfADocument) {
    const JsonReader emitter = reader.at("emitter").requireObject({"rate", "life", "tint", "size", "mode", "burst"});
    EXPECT_EQ(emitter.at("rate").readInteger(), 30);
    EXPECT_FLOAT_EQ(emitter.at("life").readFloat(), 1.5F);
    EXPECT_EQ(emitter.at("tint").readColor(), *math::Color::parse("#FF8800"));
    EXPECT_EQ(emitter.at("size").readVec2(), math::Vec2(2.0F, 3.0F));
    EXPECT_EQ(emitter.at("mode").readName<ProcessMode>(), ProcessMode::Pausable);
    EXPECT_TRUE(emitter.at("burst").readBool());
    EXPECT_EQ(reader.at("layers").item(0).at("name").readText(), "sky");
    EXPECT_EQ(reader.at("layers").size(), 2U);
    EXPECT_EQ(reader.at("count").readInteger(), 3);
    EXPECT_FALSE(reader.find("missing").has_value());
}

// Each refusal names the file, the key with the items of its lists and what the value needs, and shows what was given.
TEST_F(JsonReaderTest, RefusesAWrongValueWithTheFileAndTheKey) {
    EXPECT_EQ(refusal([this] { (void)reader.at("layers").item(1).at("name").readText(); }), "The key \"layers[1].name\" of \"effects/fire.json\" needs a text, not 4.");
    EXPECT_EQ(refusal([this] { (void)reader.at("emitter").at("tint").readNumber(); }), "The key \"emitter.tint\" of \"effects/fire.json\" needs a number, not \"#FF8800\".");
    EXPECT_EQ(refusal([this] { (void)reader.at("emitter").at("life").readInteger(); }), "The key \"emitter.life\" of \"effects/fire.json\" needs a whole number, not 1.5.");
    EXPECT_EQ(refusal([this] { (void)reader.at("emitter").at("rate").readName<ProcessMode>(); }), "The key \"emitter.rate\" of \"effects/fire.json\" needs \"inherit\", \"pausable\", \"whenPaused\", \"always\" or \"disabled\", not 30.");
    EXPECT_EQ(refusal([this] { (void)reader.at("emitter").at("speed"); }), "The file \"effects/fire.json\" lacks the key \"emitter.speed\".");
    EXPECT_EQ(refusal([this] { (void)reader.at("layers").item(2); }), "The key \"layers\" of \"effects/fire.json\" holds 2 items, so it has no item 2.");
    EXPECT_EQ(refusal([this] { (void)reader.at("emitter").requireObject({"rate", "life"}); }), "The key \"emitter\" of \"effects/fire.json\" has the unknown key \"burst\". It takes \"rate\" or \"life\".");
    EXPECT_EQ(refusal([this] { (void)reader.at("count").requireList(); }), "The key \"count\" of \"effects/fire.json\" needs a list, not 3.0.");
    EXPECT_NE(refusal([] { (void)JsonReader::parse("{\"a\": }", "effects/fire.json"); }).find("line 1"), std::string::npos);
}

} // namespace haylen::core
