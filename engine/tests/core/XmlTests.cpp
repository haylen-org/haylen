#include <gtest/gtest.h>

#include <stdexcept>
#include <string>

#include "haylen/core/Xml.hpp"

namespace haylen::core {

TEST(XmlTest, ReadsBackTheTreeThatItWrote) {
    const Xml::Node catalog{.name = "catalog", .attributes = {{.name = "city", .value = "Rio & \"Niterói\""}}, .children = {{.name = "ferry", .attributes = {{.name = "id", .value = "7"}}, .text = "a < b"}, {.name = "ferry"}}};
    EXPECT_EQ(Xml::parse(Xml::write(catalog)), catalog);
    EXPECT_EQ(Xml::parse(Xml::write(catalog, 4)).children[0], catalog.children[0]);

    ASSERT_NE(catalog.findChild("ferry"), nullptr);
    ASSERT_NE(catalog.findChild("ferry")->findAttribute("id"), nullptr);
    EXPECT_EQ(*catalog.findChild("ferry")->findAttribute("id"), "7");
    EXPECT_EQ(catalog.findChild("train"), nullptr);
    EXPECT_EQ(catalog.findAttribute("id"), nullptr);
}

TEST(XmlTest, RefusesWhatIsNoXml) {
    for (const char* text : {"", "plain", "<a>", "<a></b>"}) {
        EXPECT_THROW(static_cast<void>(Xml::parse(text)), std::runtime_error) << text;
    }

    EXPECT_THROW(static_cast<void>(Xml::write({.name = "two words"})), std::runtime_error);
    EXPECT_THROW(static_cast<void>(Xml::write({.name = "a", .text = "\x01"})), std::runtime_error);
}

// A document nests as deep as the bound and no deeper, whichever way it goes.
TEST(XmlTest, BoundsHowDeepADocumentNests) {
    Xml::Node deepest{.name = "a"};
    for (int level = 1; level < Xml::kMaxDepth; ++level) {
        Xml::Node outer{.name = "a"};
        outer.children.push_back(std::move(deepest));
        deepest = std::move(outer);
    }

    EXPECT_EQ(Xml::parse(Xml::write(deepest)), deepest);
    Xml::Node deeper{.name = "a"};
    deeper.children.push_back(std::move(deepest));
    EXPECT_THROW(static_cast<void>(Xml::write(deeper)), std::runtime_error);

    std::string text;
    for (int level = 0; level <= Xml::kMaxDepth; ++level) {
        text = "<a>" + text + "</a>";
    }
    EXPECT_THROW(static_cast<void>(Xml::parse(text)), std::runtime_error);
}

} // namespace haylen::core
