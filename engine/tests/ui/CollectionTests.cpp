#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/text/Direction.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/CollectionCell.hpp"
#include "haylen/ui/CollectionItems.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "support/AllocationTracker.hpp"
#include "support/UiFixture.hpp"
#include "ui/ScrollArbiter.hpp"

namespace haylen::ui {

class CollectionTest : public ::testing::Test, public test::UiFixture {
  protected:
    // A source that counts the fields its cells read, which tells how many items were bound.
    class CountingSource final : public CollectionItems {
      public:
        void readValue(std::size_t index, std::string_view field, core::Json& value) const override {
            ++reads;
            CollectionItems::readValue(index, field, value);
        }

        mutable std::size_t reads = 0;
    };

    // A kind of a test that builds on a collection as a kind of a plugin does: it gives the collection one type of rows, takes the presses of the item `i2` and paints a mark at the start of every cell.
    class MarkedList final : public Collection {
      public:
        MarkedList() {
            core::Json title{{"kind", "label"}, {"part", "title"}, {"bind", {{"text", "title"}}}, {"height", 60}};
            core::Json row{{"template", std::move(title)}, {"estimatedSize", 60}};
            setTypes(core::Json{{"row", std::move(row)}});
        }

        static void describe(KindBuilder<MarkedList>& builder) {
            builder.name("MarkedList").parts({"cell"});
            describeBehavior(builder);
        }

        std::size_t taken = 0;
        std::size_t painted = 0;

      protected:
        [[nodiscard]] bool takePress(Context&, std::size_t index, const math::Rect2D&, std::optional<math::Vec2>) override {
            if (getSource()->getId(index) != "i2") {
                return false;
            }

            ++taken;
            return true;
        }

        void paintCell(Painter& painter, Context&, const CollectionCell&, const math::Rect2D& rect) override {
            ++painted;
            painter.drawShape({.bounds = {rect.x, rect.y, 4.0F, rect.height}, .color = math::Color::white()});
        }
    };

    // A list 600 units tall of rows 60 units tall, which shows ten rows.
    static constexpr const char* kRows = R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "cacheAhead": 0, "cacheBehind": 0, "poolSize": 4, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}, "estimatedSize": 60}}})";

    // Items with the ids `i<first>` and on and a title each, of one type or of none.
    [[nodiscard]] static std::vector<CollectionItems::Item> makeItems(std::size_t count, std::size_t first = 1, const std::string& type = {}) {
        std::vector<CollectionItems::Item> items(count);
        for (std::size_t index = 0; index < count; ++index) {
            const std::string id = "i" + std::to_string(first + index);
            items[index] = {.id = id, .type = type, .fields = {{"title", id}}};
        }

        return items;
    }

    std::shared_ptr<Gui> mountCollection(const std::string& collection) {
        return mount(R"({"kind": "column", "children": [)" + collection + "]}");
    }

    std::shared_ptr<CountingSource> show(Collection& collection, std::vector<CollectionItems::Item> items) {
        auto source = std::make_shared<CountingSource>();
        source->assign(std::move(items));
        collection.setSource(source);
        frames(3);
        return source;
    }

    [[nodiscard]] static debug::ObjectCounter::Snapshot getCells() {
        const std::optional<debug::ObjectCounter::Snapshot> cells = debug::ObjectCounter::find("UiCell");
        if (!cells) {
            throw std::logic_error("No object counter counts the cells of collections.");
        }

        return *cells;
    }

    [[nodiscard]] static const math::Rect2D& getItemBounds(const Collection& collection, std::size_t index) {
        const CollectionCell* cell = collection.findCell(index);
        if (cell == nullptr) {
            throw std::logic_error("The item " + std::to_string(index) + " has no cell.");
        }

        return cell->getRoot().getBounds();
    }

    // Pulls a list down with a finger through distances from where it lands, a frame each, and lets go.
    void pull(const Collection& list, const std::vector<float>& distances) {
        const math::Vec2 start = list.getBounds().getCenter() - math::Vec2{0.0F, 200.0F};
        math::Vec2 place = start;
        touch(platform::Event::Type::TouchBegan, 1, start);
        for (const float distance : distances) {
            frames();
            place = start + math::Vec2{0.0F, distance};
            touch(platform::Event::Type::TouchMoved, 1, place);
        }

        frames();
        touch(platform::Event::Type::TouchEnded, 1, place);
        frames();
    }

    // How far the first row of a list lies under its top.
    [[nodiscard]] static float getTop(const Collection& list) {
        return getItemBounds(list, 0).y - list.getBounds().y;
    }

    // The width the cells of a collection that scrolls take, which leave the lane of the scroll bar.
    // The first press of a player who could not see the ring only shows it, so tests that navigate show it with a direction that leads nowhere.
    void showRing() {
        key(input::Key::Left);
    }

    // The opacity the last frame drew a text with, or -1 when it drew no such text.
    [[nodiscard]] float getTextAlpha(std::string_view content) {
        const DrawListPlayer::Drawn drawn = inspect(getUi());
        for (const DrawListPlayer::DrawnText& text : drawn.texts) {
            if (text.content == content) {
                return text.style.color.a;
            }
        }

        return -1.0F;
    }

    [[nodiscard]] std::size_t countEvents(std::string_view name) const {
        return UiFixture::countEvents("list:" + std::string(name));
    }
};

TEST_F(CollectionTest, KeepsTheCellsBoundedWhileScrollingOneHundredThousandItems) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    const debug::ObjectCounter::Snapshot before = getCells();
    show(list, makeItems(100000));
    const math::Rect2D area = list.getBounds();
    ASSERT_FLOAT_EQ(area.height, 600.0F);

    // Ten rows show, one more line binds on each side, a line beyond them stays bound and the pool keeps four cells.
    std::uint64_t created = 0;
    for (int step = 0; step < 40; ++step) {
        wheel(area.getCenter(), -600.0F / 64.0F);
        frames();
        EXPECT_LE(getCells().alive - before.alive, 18U) << step;

        if (step == 4) {
            created = getCells().created - before.created;
        }
    }

    EXPECT_EQ(getCells().created - before.created, created);

    list.setScrollOffset(1.0e12);
    frames(3);
    const math::Rect2D last = getItemBounds(list, 99999);
    EXPECT_NEAR(last.getBottom(), area.getBottom(), 0.5F);
}

TEST_F(CollectionTest, ScrollsByThePointsOfATrackpadAndTheLinesOfAWheel) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    show(list, makeItems(200));
    // A trackpad moves the list under the pointer in the frame its scroll arrives.
    pointer(platform::Event::Type::MouseMove, list.getBounds().getCenter());
    frames();
    wheel(list.getBounds().getCenter(), -45.0F, 0.0F, true);
    EXPECT_NEAR(list.getScrollOffset(), 45.0, 0.5);

    // A step of a wheel glides by `scrollLine` instead of jumping there.
    wheel(list.getBounds().getCenter(), -1.0F);
    frames();
    EXPECT_GT(list.getScrollOffset(), 45.5);
    EXPECT_LT(list.getScrollOffset(), 108.5);
    frames(60);
    EXPECT_NEAR(list.getScrollOffset(), 109.0, 0.5);
}

// A slow scroll moves every row by the same pixels of the screen, as far as it scrolled on any density and never by a whole unit of the UI at once, while the gaps between rows of a fractional height stay as they are.
TEST_F(CollectionTest, MovesEveryRowByTheSamePixelsAsItScrolls) {
    for (const float pixelDensity : {1.0F, 2.0F, 3.0F}) {
        SCOPED_TRACE(pixelDensity);
        getFixture().device().setPixelDensity(pixelDensity);
        frames(2);
        auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 3.3, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 47.3}, "estimatedSize": 47.3}}})");
        Collection& list = gui->getCollection("list");
        show(list, makeItems(200));
        const math::Vec2 center = list.getBounds().getCenter();
        pointer(platform::Event::Type::MouseMove, center);

        // The gesture of the wheel over the list before this one ends first.
        frames(30);
        wheel(center, -100.0F, 0.0F, true);
        const auto unitsOfPoint = static_cast<float>(list.getScrollOffset() / 100.0);
        ASSERT_GT(unitsOfPoint, 0.0F);

        const float pixels = getUi().getBackend().getDensity().y;
        const std::size_t first = 6;
        const std::size_t last = 11;
        const float start = getItemBounds(list, first).y * pixels;
        for (int step = 1; step <= 12; ++step) {
            std::vector<float> places;
            for (std::size_t index = first; index <= last; ++index) {
                places.push_back(getItemBounds(list, index).y * pixels);
            }

            wheel(center, -1.0F / (pixels * unitsOfPoint), 0.0F, true);
            const float moved = places.front() - getItemBounds(list, first).y * pixels;
            EXPECT_NEAR(start - getItemBounds(list, first).y * pixels, static_cast<float>(step), 1.01F) << "Step " << step;
            for (std::size_t index = first; index <= last; ++index) {
                const float place = getItemBounds(list, index).y * pixels;
                EXPECT_NEAR(places[index - first] - place, moved, 0.01F) << "Row " << index << " in step " << step << " at " << pixelDensity;
                EXPECT_NEAR(place, std::round(place), 0.01F) << "Row " << index << " in step " << step << " at " << pixelDensity;
            }
        }
    }
}

// A row that only moves with the scroll keeps its layout and its paint, so a fling costs the rows that come into view alone.
TEST_F(CollectionTest, ScrollsWithoutLayingOutOrPaintingTheRowsThatStay) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    show(list, makeItems(200));
    const math::Vec2 center = list.getBounds().getCenter();
    pointer(platform::Event::Type::MouseMove, center);
    frames();
    wheel(center, -65.0F, 0.0F, true);
    frames(2);

    const math::Rect2D before = getItemBounds(list, 5);
    const std::uint64_t records = list.findCell(5)->getRoot().getPaintRecords();
    for (int step = 0; step < 10; ++step) {
        wheel(center, -3.0F, 0.0F, true);
        EXPECT_EQ(getUi().getContext().getLayoutStats().arranges, 0U) << step;
    }

    EXPECT_NEAR(before.y - getItemBounds(list, 5).y, 30.0F, 1.0F);
    EXPECT_EQ(list.findCell(5)->getRoot().getPaintRecords(), records);
}

// The part of a list that the keyboard covers joins the end of its content while the keyboard shows, so its last items scroll above the keyboard, and the list goes back within its content once the keyboard hides.
TEST_F(CollectionTest, ScrollsTheItemsThatTheKeyboardCoversAboveIt) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    show(list, makeItems(20));
    const float top = list.getBounds().y + 300.0F;
    getEngine().handleEvent({.type = platform::Event::Type::KeyboardChanged, .keyboardFrame = {0.0F, top, 1920.0F, 1080.0F - top}});
    frames(2);

    pointer(platform::Event::Type::MouseMove, list.getBounds().getCenter());
    frames();
    wheel(list.getBounds().getCenter(), -5000.0F, 0.0F, true);
    frames(60);
    EXPECT_NEAR(getItemBounds(list, 19).getBottom(), top, 0.5) << "The last item stays under the keyboard.";

    getEngine().handleEvent({.type = platform::Event::Type::KeyboardChanged});
    frames(120);
    EXPECT_NEAR(getItemBounds(list, 19).getBottom(), list.getBounds().getBottom(), 0.5);
}

TEST_F(CollectionTest, RecyclesCellsOfTheRightType) {
    // clang-format off
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "poolSize": 2, "types": {
        "header": {"template": {"kind": "sectionTitle", "part": "heading", "bind": {"text": "title"}}},
        "row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}
    }})");
    // clang-format on
    Collection& list = gui->getCollection("list");
    std::vector<CollectionItems::Item> items = makeItems(1000, 1, "row");
    for (std::size_t index = 0; index < items.size(); index += 10) {
        items[index].type = "header";
    }

    show(list, items);

    for (int step = 0; step < 30; ++step) {
        wheel(list.getBounds().getCenter(), -5.0F);
        frames();
        const std::optional<std::pair<std::size_t, std::size_t>> visible = list.getVisibleRange();
        ASSERT_TRUE(visible.has_value());
        const auto [first, last] = *visible;
        for (std::size_t index = first; index <= last; ++index) {
            const CollectionCell* cell = list.findCell(index);
            ASSERT_NE(cell, nullptr);
            const bool header = index % 10 == 0;
            EXPECT_EQ(cell->getType(), header ? "header" : "row");
            EXPECT_NE(cell->findPart(header ? "heading" : "title"), nullptr);
            EXPECT_EQ(cell->getItem(), "i" + std::to_string(index + 1));
        }
    }
}

TEST_F(CollectionTest, BindsOnlyNewlyVisibleItems) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    const std::shared_ptr<CountingSource> source = show(list, makeItems(1000));
    frames(5);
    const std::size_t reads = source->reads;
    frames(30);
    EXPECT_EQ(source->reads, reads);

    list.scrollBy(60.0, false);
    frames(2);
    EXPECT_EQ(source->reads, reads + 1);
}

// The cells that leave the view stay bound within the length behind it, so a scroll back shows them without binding them again, and they go once they pass that length.
TEST_F(CollectionTest, KeepsTheCellsBehindTheViewWithinItsCacheLength) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "cacheAhead": 0, "cacheBehind": 1, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}, "estimatedSize": 60}}})");
    Collection& list = gui->getCollection("list");
    const std::shared_ptr<CountingSource> source = show(list, makeItems(1000));
    frames(5);
    const CollectionCell* first = list.findCell(0);
    ASSERT_NE(first, nullptr);

    list.scrollBy(600.0, false);
    frames(3);
    EXPECT_EQ(list.findCell(0), first);
    const std::size_t reads = source->reads;

    list.scrollBy(-600.0, false);
    frames(3);
    EXPECT_EQ(list.findCell(0), first);
    EXPECT_EQ(source->reads, reads);

    list.scrollBy(1800.0, false);
    frames(3);
    EXPECT_EQ(list.findCell(0), nullptr);
    EXPECT_THROW(gui->set("list", {{"cacheBehind", 5}}), std::invalid_argument);
}

// An item replaced with its id or with a changed field binds again in the cell it has, an item replaced with another id takes the place of the old one, and an item moved up lands at its place.
TEST_F(CollectionTest, ReplacesUpdatesAndMovesItemsFromCpp) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    const std::shared_ptr<CountingSource> source = show(list, makeItems(20, 1, "row"));
    const CollectionCell* cell = list.findCell(2);
    ASSERT_NE(cell, nullptr);

    // The places of the texts on the screen, since the cell of an item draws its title.
    const auto getTop = [this](std::string_view title) { return findDrawnText(getUi(), title).origin.y; };
    const float third = getTop("i3");
    source->update(2, "title", "Changed");
    frames(2);
    EXPECT_EQ(list.findCell(2), cell);
    EXPECT_EQ(getTop("Changed"), third);

    source->replace(2, {.id = "i3", .type = "row", .fields = {{"title", "Same id"}}});
    frames(2);
    EXPECT_EQ(getTop("Same id"), third);
    source->replace(3, {.id = "other", .type = "row", .fields = {{"title", "Other"}}});
    frames(60);
    EXPECT_NEAR(getTop("Other"), third + 60.0F, 0.5F);

    source->move(5, 1);
    frames(60);
    EXPECT_NEAR(getTop("i6"), third - 60.0F, 0.5F);
    EXPECT_NEAR(getTop("i2"), third, 0.5F);

    EXPECT_THROW(source->replace(30, {.id = "far"}), std::out_of_range);
    EXPECT_THROW(source->replace(4, {.id = "i1"}), std::invalid_argument);
    EXPECT_THROW(source->update(30, "title", "Far"), std::out_of_range);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(CollectionTest, KeepsTheAnchorWhenItemsAreInsertedAbove) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    const std::shared_ptr<CountingSource> source = show(list, makeItems(1000));
    list.setScrollOffset(500.0 * 60.0);
    frames(3);
    const float y = getItemBounds(list, 500).y;
    const double offset = list.getScrollOffset();

    source->insert(0, makeItems(20, 2000));
    frames(2);
    EXPECT_NEAR(getItemBounds(list, 520).y, y, 0.5F);
    EXPECT_NEAR(list.getScrollOffset(), offset + 20.0 * 60.0, 0.5);
}

TEST_F(CollectionTest, KeepsTheAnchorWhenItemsAboveAreMeasured) {
    // Rows are estimated at 40 units and measure 60, so every row measured above the view would push the rows in view down without the anchor.
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}, "estimatedSize": 40}}})");
    Collection& list = gui->getCollection("list");
    show(list, makeItems(1000));
    list.scrollTo(300, {.align = Collection::ScrollAlign::Start, .offset = 0.0F, .animated = false});
    frames(6);
    ASSERT_NEAR(getItemBounds(list, 300).y, list.getBounds().y, 0.5F);

    for (int step = 0; step < 10; ++step) {
        const float before = getItemBounds(list, 300).y;
        list.scrollBy(-30.0, false);
        frames();
        EXPECT_NEAR(getItemBounds(list, 300).y, before + 30.0F, 0.5F) << step;
    }
}

TEST_F(CollectionTest, KeepsTheFocusOnTheItemWhenItemsAreInsertedAbove) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    const std::shared_ptr<CountingSource> source = show(list, makeItems(1000));
    list.focusItem(49);
    frames(40);
    ASSERT_EQ(getFocusedItem(), "i50");
    const float y = getItemBounds(list, 49).y;

    source->insert(0, makeItems(5, 2000));
    frames(2);
    EXPECT_EQ(getFocusedItem(), "i50");
    EXPECT_NEAR(getItemBounds(list, 54).y, y, 0.5F);
}

TEST_F(CollectionTest, KeepsTheFocusWhenTheFocusedItemScrollsOutOfView) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    show(list, makeItems(1000));
    const debug::ObjectCounter::Snapshot before = getCells();
    list.focusItem(2);
    frames(3);
    showRing();
    ASSERT_EQ(getFocusedItem(), "i3");

    // The wheel takes the item away, and the focus stays on it while no cell shows it.
    wheel(list.getBounds().getCenter(), -200.0F * 60.0F, 0.0F, true);
    frames(3);
    EXPECT_EQ(list.findCell(2), nullptr);
    EXPECT_EQ(getFocusedItem(), "i3");
    EXPECT_LE(getCells().alive, before.alive + 4U);

    // The first direction brings the item back into view, and the next one moves the focus.
    key(input::Key::Down);
    frames(40);
    EXPECT_EQ(getFocusedItem(), "i3");
    EXPECT_TRUE(list.getBounds().contains(getItemBounds(list, 2)));
    key(input::Key::Down);
    EXPECT_EQ(getFocusedItem(), "i4");
}

TEST_F(CollectionTest, MovesTheFocusPastTheVisibleItems) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    show(list, makeItems(1000));
    list.focusItem(0);
    frames(3);
    showRing();

    for (int step = 0; step < 40; ++step) {
        key(input::Key::Down);
    }

    frames(40);
    EXPECT_EQ(getFocusedItem(), "i41");
    EXPECT_TRUE(list.getBounds().contains(getItemBounds(list, 40)));
}

// The focused row of a list lies whole outside the fade of the edges, going down and up again, while the rows at the ends rest there.
TEST_F(CollectionTest, KeepsTheFocusedRowClearOfTheFade) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    show(list, makeItems(40));
    const math::Rect2D area = list.getBounds();
    const float fade = getMetric(Theme::Metric::ScrollFade);
    list.focusItem(0);
    frames(10);
    showRing();
    // clang-format off
    const auto step = [this, &list](input::Key code, int count) {
        for (int index = 0; index < count; ++index) {
            key(code);
        }

        frames(60);
        return getItemBounds(list, *list.getFocusedIndex());
    };
    // clang-format on

    EXPECT_NEAR(step(input::Key::Down, 15).getBottom(), area.getBottom() - fade, 1.0F);
    EXPECT_NEAR(step(input::Key::Up, 10).y, area.y + fade, 1.0F);
    EXPECT_NEAR(step(input::Key::Up, 10).y, area.y, 1.0F);
    EXPECT_NEAR(step(input::Key::Down, 60).getBottom(), area.getBottom(), 1.0F);
}

TEST_F(CollectionTest, ScrollsToItemsWithTheRequestedAlignment) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}, "estimatedSize": 40}}})");
    Collection& list = gui->getCollection("list");
    show(list, makeItems(10000));
    const math::Rect2D area = list.getBounds();
    // clang-format off
    const auto scrollTo = [&](std::size_t index, Collection::ScrollAlign align) {
        list.scrollTo(index, {.align = align, .offset = 0.0F, .animated = false});
        frames(8);
        return getItemBounds(list, index);
    };
    // clang-format on

    EXPECT_NEAR(scrollTo(4999, Collection::ScrollAlign::Start).y, area.y, 0.5F);
    EXPECT_NEAR(scrollTo(4999, Collection::ScrollAlign::Center).getCenter().y, area.getCenter().y, 0.5F);
    EXPECT_NEAR(scrollTo(4999, Collection::ScrollAlign::End).getBottom(), area.getBottom(), 0.5F);

    static_cast<void>(scrollTo(0, Collection::ScrollAlign::Start));
    EXPECT_NEAR(scrollTo(4999, Collection::ScrollAlign::Nearest).getBottom(), area.getBottom(), 0.5F);
    static_cast<void>(scrollTo(9999, Collection::ScrollAlign::End));
    EXPECT_NEAR(scrollTo(4999, Collection::ScrollAlign::Nearest).y, area.y, 0.5F);

    // An item already in view stays where it is.
    const float shown = getItemBounds(list, 5002).y;
    EXPECT_NEAR(scrollTo(5002, Collection::ScrollAlign::Nearest).y, shown, 0.5F);
}

TEST_F(CollectionTest, AnimatesScrollsAndSettlesOnTheTarget) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    show(list, makeItems(1000));
    list.scrollTo(300, {.align = Collection::ScrollAlign::Start, .offset = 0.0F, .animated = true});
    frames(2);
    const double early = list.getScrollOffset();
    EXPECT_GT(early, 0.0);
    EXPECT_LT(early, 300.0 * 60.0);
    frames(60);
    EXPECT_NEAR(list.getScrollOffset(), 300.0 * 60.0, 0.5);
}

TEST_F(CollectionTest, PlacesGridSpansAndFullWidthHeaders) {
    // clang-format off
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "layout": "grid", "lanes": 3, "gap": 10, "types": {
        "header": {"template": {"kind": "label", "part": "heading", "bind": {"text": "title"}, "height": 40}, "span": "full"},
        "cell": {"template": {"kind": "label", "part": "title", "bind": {"text": "title", "height": "size"}}}
    }})");
    // clang-format on
    Collection& list = gui->getCollection("list");
    std::vector<CollectionItems::Item> items = makeItems(30, 1, "cell");
    for (std::size_t index = 0; index < items.size(); ++index) {
        items[index].fields["size"] = index == 2 ? 90 : 50;

        if (index % 7 == 0) {
            items[index].type = "header";
        }
    }

    show(list, items);
    const math::Rect2D area = list.getBounds();
    const float width = area.width;
    const float lane = (width - 20.0F) / 3.0F;

    EXPECT_FLOAT_EQ(getItemBounds(list, 0).width, width);
    EXPECT_FLOAT_EQ(getItemBounds(list, 0).x, area.x);

    for (const std::size_t index : {1U, 2U, 3U}) {
        EXPECT_NEAR(getItemBounds(list, index).width, lane, 1.0F);
        EXPECT_FLOAT_EQ(getItemBounds(list, index).height, 90.0F);
    }

    EXPECT_NEAR(getItemBounds(list, 2).x, area.x + (lane + 10.0F) * 1.0F, 1.0F);
    EXPECT_FLOAT_EQ(getItemBounds(list, 4).height, 50.0F);
    EXPECT_NEAR(getItemBounds(list, 4).y, getItemBounds(list, 1).getBottom() + 10.0F, 0.5F);
    EXPECT_FLOAT_EQ(getItemBounds(list, 7).width, width);
}

// Items of a staggered grid join the lane that ends first at their own lengths, a header takes the whole line below the longest lane, the focus moves down its lane, and the cells stay bounded through many items.
TEST_F(CollectionTest, PlacesAStaggeredGridInLanesThatTheFocusFollows) {
    // clang-format off
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "layout": "staggered", "lanes": 3, "gap": 10, "cacheAhead": 0, "cacheBehind": 0, "poolSize": 4, "types": {
        "header": {"template": {"kind": "label", "part": "heading", "bind": {"text": "title"}, "height": 40}, "span": "full"},
        "cell": {"template": {"kind": "label", "part": "title", "bind": {"text": "title", "height": "size"}}, "estimatedSize": 80}
    }})");
    // clang-format on
    Collection& list = gui->getCollection("list");
    const debug::ObjectCounter::Snapshot before = getCells();
    const std::vector<int> pattern{120, 60, 90, 60, 60, 150, 70};
    std::vector<CollectionItems::Item> items = makeItems(10000, 1, "cell");
    for (std::size_t index = 0; index < items.size(); ++index) {
        items[index].fields["size"] = pattern[index % pattern.size()];
    }

    items[6].type = "header";
    show(list, items);
    frames(3);
    const math::Rect2D area = list.getBounds();
    const float lane = (area.width - 20.0F) / 3.0F;

    EXPECT_NEAR(getItemBounds(list, 3).x, area.x + lane + 10.0F, 1.0F);
    EXPECT_NEAR(getItemBounds(list, 3).y, area.y + 70.0F, 0.5F);
    EXPECT_NEAR(getItemBounds(list, 4).x, area.x + (lane + 10.0F) * 2.0F, 1.0F);
    EXPECT_NEAR(getItemBounds(list, 4).y, area.y + 100.0F, 0.5F);
    EXPECT_NEAR(getItemBounds(list, 5).x, area.x, 1.0F);
    EXPECT_NEAR(getItemBounds(list, 5).y, area.y + 130.0F, 0.5F);
    EXPECT_FLOAT_EQ(getItemBounds(list, 6).width, area.width);
    EXPECT_NEAR(getItemBounds(list, 6).y, area.y + 290.0F, 0.5F);

    list.focusItem(1);
    frames(3);
    showRing();
    key(input::Key::Down);
    frames(3);
    EXPECT_EQ(getFocusedItem(), "i4");

    for (int step = 0; step < 30; ++step) {
        wheel(area.getCenter(), -600.0F / 64.0F);
        frames();
        EXPECT_LE(getCells().alive - before.alive, 48U) << step;
    }

    // The scroll to an item aims again while the items on the way are measured, and then the end of the content is the end of its longest lane.
    list.scrollTo(9999, {.align = Collection::ScrollAlign::End, .offset = 0.0F, .animated = false});
    frames(5);
    EXPECT_LE(getItemBounds(list, 9999).getBottom(), area.getBottom() + 0.5F);
    list.setScrollOffset(1.0e12);
    frames(3);
    float farthest = 0.0F;
    for (std::size_t index = 9990; index < 10000; ++index) {
        farthest = std::max(farthest, getItemBounds(list, index).getBottom());
    }

    EXPECT_NEAR(farthest, area.getBottom(), 0.5F);
}

TEST_F(CollectionTest, PinsTheCurrentSectionHeader) {
    // clang-format off
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "types": {
        "header": {"template": {"kind": "label", "part": "heading", "bind": {"text": "title"}, "height": 40}, "sticky": true, "estimatedSize": 40},
        "row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}, "estimatedSize": 60}
    }})");
    // clang-format on
    Collection& list = gui->getCollection("list");
    std::vector<CollectionItems::Item> items = makeItems(200, 1, "row");
    for (std::size_t index = 0; index < items.size(); index += 20) {
        items[index].type = "header";
    }

    const std::shared_ptr<CountingSource> source = show(list, items);
    const math::Rect2D area = list.getBounds();
    const double section = 40.0 + 19.0 * 60.0;

    list.setScrollOffset(section + 300.0);
    frames(3);
    EXPECT_FLOAT_EQ(getItemBounds(list, 20).y, area.y);

    list.setScrollOffset(section * 2.0 - 20.0);
    frames(3);
    EXPECT_NEAR(getItemBounds(list, 40).y, area.y + 20.0F, 0.5F);
    EXPECT_NEAR(getItemBounds(list, 20).getBottom(), getItemBounds(list, 40).y, 0.5F);

    // An item that a scroll brings to the start of the view comes to rest below the header of its section, from either side.
    for (const Collection::ScrollAlign align : {Collection::ScrollAlign::Start, Collection::ScrollAlign::Nearest}) {
        list.scrollTo(70, {.align = align, .offset = 0.0F, .animated = false});
        frames(10);
        EXPECT_NEAR(getItemBounds(list, 70).y, area.y + 40.0F, 0.5F);
        list.scrollTo(110, {.align = Collection::ScrollAlign::Start, .offset = 0.0F, .animated = false});
        frames(10);
    }

    // A row that moves inside the section slides, while the header stays at the start of the view.
    list.setScrollOffset(section + 300.0);
    frames(10);
    const float row = getItemBounds(list, 27).y;
    source->move(27, 28);
    frames(1);
    EXPECT_NEAR(getItemBounds(list, 28).y, row, 30.0F);
    EXPECT_FLOAT_EQ(getItemBounds(list, 20).y, area.y);
}

// The rows end at the lower edge of a header without a surface, also while the next header pushes it out, and pass under a header on a panel, and a press on either header reaches no row.
TEST_F(CollectionTest, EndsTheRowsAtAStickyHeaderWithoutASurface) {
    const std::vector<std::pair<std::string, bool>> headers{{R"({"kind": "label", "part": "heading", "bind": {"text": "title"}, "height": 40})", true}, {R"({"kind": "panel", "height": 40, "children": [{"kind": "label", "part": "heading", "bind": {"text": "title"}}]})", false}};
    for (const auto& [header, ends] : headers) {
        auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "selection": "single", "types": {"header": {"template": )" + header + R"(, "sticky": true, "interactive": false, "estimatedSize": 40}, "row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}, "estimatedSize": 60}}})");
        Collection& list = gui->getCollection("list");
        std::vector<CollectionItems::Item> items = makeItems(60, 1, "row");
        items[0].type = "header";
        items[20].type = "header";
        show(list, items);

        const math::Rect2D area = list.getBounds();
        const double section = 40.0 + 19.0 * 60.0;
        for (const double offset : {300.0, section - 20.0}) {
            list.setScrollOffset(offset);
            frames(3);
            const float edge = ends ? getItemBounds(list, 0).getBottom() : area.y;
            const std::span<const Backend::Fade> fades = getUi().getBackend().getFades();
            const auto top = std::ranges::find_if(fades, [](const Backend::Fade& fade) { return fade.edges.top > 0.0F; });
            ASSERT_NE(top, fades.end()) << header << " at " << offset;
            EXPECT_NEAR(top->area.y, edge, 0.5F) << header << " at " << offset;
            click({area.getCenter().x, area.y + 10.0F});
            EXPECT_TRUE(list.getSelected().empty()) << header << " at " << offset;
        }

        getUi().unmount(*gui);
    }
}

TEST_F(CollectionTest, KeepsSelectionAndFocusThroughAReorder) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "selection": "multiple", "selected": ["i2", "i9"], "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}})");
    Collection& list = gui->getCollection("list");
    std::vector<CollectionItems::Item> items = makeItems(20);
    const std::shared_ptr<CountingSource> source = show(list, items);
    list.focusItem(8);
    frames(3);
    ASSERT_EQ(getFocusedItem(), "i9");

    std::ranges::reverse(items);
    source->assign(items);
    frames(3);
    std::set<std::string> chosen;
    for (const std::size_t index : list.getSelected()) {
        chosen.insert(std::string(source->getId(index)));
    }

    EXPECT_EQ(chosen, (std::set<std::string>{"i2", "i9"}));
    EXPECT_EQ(getFocusedItem(), "i9");
    EXPECT_EQ(list.getFocusedIndex(), 11U);
}

// A theme read again from its file restyles the list in place, so the items the person selected, the focused item and the place of the scroll stay.
TEST_F(CollectionTest, KeepsSelectionFocusAndScrollWhenTheThemeReloads) {
    getUi().addTheme(getEngine(), core::JsonReader(core::Json::parse(R"({"name": "edited", "colors": {"accent": "#FFC80000"}})"), "theme.json"));
    getUi().setTheme("edited");
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "selection": "multiple", "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}})");
    Collection& list = gui->getCollection("list");
    show(list, makeItems(40));
    click(getItemBounds(list, 2).getCenter());
    click(getItemBounds(list, 4).getCenter());
    list.focusItem(4);
    list.setScrollOffset(120.0);
    frames(3);
    ASSERT_EQ(list.getSelected(), (std::vector<std::size_t>{2, 4}));
    ASSERT_EQ(getFocusedItem(), "i5");
    const float offset = getItemBounds(list, 4).y;

    getUi().addTheme(getEngine(), core::JsonReader(core::Json::parse(R"({"name": "edited", "colors": {"accent": "#FF00C800"}})"), "theme.json"));
    frames(3);
    EXPECT_EQ(getUi().getTheme().getColor(Theme::Color::Accent).toRgba8(), math::Color::fromRgba8(0, 200, 0).toRgba8());
    EXPECT_EQ(list.getSelected(), (std::vector<std::size_t>{2, 4}));
    EXPECT_EQ(getFocusedItem(), "i5");
    EXPECT_EQ(getItemBounds(list, 4).y, offset);
}

// A finger that lifts an item with a long press drops it where it lifts, even when it moves and lifts in one frame.
TEST_F(CollectionTest, ReordersWhereAFingerLifts) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "reorderable": true, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}})");
    Collection& list = gui->getCollection("list");
    show(list, makeItems(20));
    const math::Vec2 grab = getItemBounds(list, 1).getCenter();
    touch(platform::Event::Type::TouchBegan, 1, grab);
    frames(static_cast<int>(getUi().getContext().getLongPressDuration() * 60.0F) + 4);
    EXPECT_EQ(findLastEvent("dragStart").value.at("item"), "i2");

    const math::Vec2 drop = getItemBounds(list, 4).getCenter() - math::Vec2{0.0F, 10.0F};
    touch(platform::Event::Type::TouchMoved, 1, drop);
    touch(platform::Event::Type::TouchEnded, 1, drop);
    frames(3);
    EXPECT_EQ(findLastEvent("reorder").value, (core::Json{{"item", "i2"}, {"from", 2}, {"to", 5}}));
}

// The items open the place under the one in the hand, and stay where they are once the app moved the item there, in both directions of reading.
TEST_F(CollectionTest, OpensThePlaceWhereTheLiftedItemLands) {
    const std::string shelf = R"("axis": "horizontal", "width": 1000, )";
    const std::string grid = R"("layout": "grid", "lanes": 3, )";
    const std::string mirrored = R"("direction": "rightToLeft", )";
    for (const std::string& layout : {std::string(), shelf, shelf + mirrored, grid, grid + mirrored}) {
        auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "reorderable": true, )" + layout + R"("types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "width": 150, "height": 60}}}})");
        Collection& list = gui->getCollection("list");
        const auto source = show(list, makeItems(20));
        std::vector<math::Vec2> places;
        for (std::size_t index = 0; index < 5; ++index) {
            places.push_back(getItemBounds(list, index).getMin());
        }

        const math::Vec2 drop = getItemBounds(list, 4).getCenter();
        touch(platform::Event::Type::TouchBegan, 1, getItemBounds(list, 1).getCenter());
        frames(static_cast<int>(getUi().getContext().getLongPressDuration() * 60.0F) + 4);
        touch(platform::Event::Type::TouchMoved, 1, drop);
        frames(60);
        for (std::size_t index = 2; index < 5; ++index) {
            EXPECT_EQ(getItemBounds(list, index).getMin(), places[index - 1]) << layout << index;
        }

        touch(platform::Event::Type::TouchEnded, 1, drop);
        frames(2);
        EXPECT_EQ(findLastEvent("reorder").value, (core::Json{{"item", "i2"}, {"from", 2}, {"to", 5}}));
        source->move(1, 4);
        for (int frame = 0; frame < 30; ++frame) {
            frames();
            for (std::size_t index = 1; index < 4; ++index) {
                ASSERT_LT((getItemBounds(list, index).getMin() - places[index]).getLength(), 1.0F) << layout << index << " in the frame " << frame;
            }
        }

        EXPECT_EQ(getItemBounds(list, 4).getMin(), places[4]);
        getUi().unmount(*gui);
        clearEvents();
    }
}

// A finger that moves an item over ten thousand others, whose places open and close under it, allocates nothing that the same finger over nothing does not.
TEST_F(CollectionTest, MovesALiftedItemWithoutAllocating) {
    // clang-format off
    const auto measure = [this](math::Vec2 start) {
        const auto wander = [this, start] {
            for (int step = 0; step < 120; ++step) {
                touch(platform::Event::Type::TouchMoved, 1, start + math::Vec2{0.0F, static_cast<float>(step < 60 ? step : 120 - step) * 5.0F});
                frames();
            }
        };

        touch(platform::Event::Type::TouchBegan, 1, start);
        frames(static_cast<int>(getUi().getContext().getLongPressDuration() * 60.0F) + 4);
        wander();
        const test::AllocationTracker tracker;
        wander();
        return tracker.getTotal();
    };
    // clang-format on
    auto plain = mount(R"({"kind": "column", "children": [{"kind": "spacer", "id": "list", "width": 400, "height": 600}]})");
    const math::Vec2 start = getBounds(*plain, "list").getMin() + math::Vec2{200.0F, 130.0F};
    const std::size_t without = measure(start);
    touch(platform::Event::Type::TouchEnded, 1, start);
    getUi().unmount(*plain);

    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "width": 400, "height": 600, "gap": 0, "reorderable": true, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}})");
    show(gui->getCollection("list"), makeItems(10000));
    stopRecording();
    EXPECT_EQ(measure(start), without);
    EXPECT_TRUE(getUi().getDrag().isDragged());
}

// The finger that lifted an item leaves for a gesture of the system, so the list keeps its order.
TEST_F(CollectionTest, KeepsItsOrderWhenTheSystemTakesTheFinger) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "reorderable": true, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}})");
    Collection& list = gui->getCollection("list");
    show(list, makeItems(20));
    touch(platform::Event::Type::TouchBegan, 1, getItemBounds(list, 1).getCenter());
    frames(static_cast<int>(getUi().getContext().getLongPressDuration() * 60.0F) + 4);
    ASSERT_EQ(countEvents("dragStart"), 1U);

    const math::Vec2 place = getItemBounds(list, 4).getCenter();
    touch(platform::Event::Type::TouchMoved, 1, place);
    frames(2);
    touch(platform::Event::Type::TouchCancelled, 1, place);
    frames(3);
    EXPECT_EQ(countEvents("reorder"), 0U);
}

TEST_F(CollectionTest, SelectsItemsAsItsSelectionModeSays) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "selection": "single", "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}})");
    Collection& list = gui->getCollection("list");
    show(list, makeItems(20));
    click(getItemBounds(list, 3).getCenter());
    click(getItemBounds(list, 5).getCenter());
    EXPECT_EQ(list.getSelected(), (std::vector<std::size_t>{5}));
    const test::RecordedEvent& selected = findLastEvent("select");
    EXPECT_EQ(selected.id, "list");
    EXPECT_EQ(selected.value.at("item"), "i6");
    EXPECT_EQ(selected.value.at("index"), 6);
    EXPECT_EQ(selected.value.at("selected"), true);

    gui->set("list", core::Json::parse(R"({"selection": "multiple"})"));
    click(getItemBounds(list, 7).getCenter());
    click(getItemBounds(list, 5).getCenter());
    EXPECT_EQ(list.getSelected(), (std::vector<std::size_t>{7}));
    EXPECT_EQ(findLastEvent("select").value.at("selected"), false);
}

TEST_F(CollectionTest, ResetsPlayerChangedPartsWhenACellIsReused) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "poolSize": 2, "types": {"row": {"template": {"kind": "toggle", "part": "switch", "bind": {"checked": "on"}, "height": 60}}}})");
    Collection& list = gui->getCollection("list");
    std::vector<CollectionItems::Item> items = makeItems(1000);
    for (CollectionItems::Item& item : items) {
        item.fields["on"] = false;
    }

    const std::shared_ptr<CountingSource> source = show(list, items);

    // The value the player changed goes back to the item before the handlers hear it.
    click(getItemBounds(list, 0).getCenter());
    const test::RecordedEvent& changed = findLastEvent("change");
    EXPECT_EQ(changed.id, "list");
    EXPECT_EQ(changed.value.at("checked"), true);
    EXPECT_EQ(changed.value.at("part"), "switch");
    EXPECT_EQ(changed.value.at("cell").at("item"), "i1");
    EXPECT_EQ(source->getItem(0).fields.at("on"), true);

    // A cell that showed the first item shows another one with the switch off, so a press turns that one on.
    list.setScrollOffset(500.0 * 60.0);
    frames(3);
    const std::optional<std::pair<std::size_t, std::size_t>> visible = list.getVisibleRange();
    ASSERT_TRUE(visible.has_value());
    const std::size_t shown = visible->first + 1;
    clearEvents();
    click(getItemBounds(list, shown).getCenter());
    EXPECT_EQ(findLastEvent("change").value.at("checked"), true);
    EXPECT_EQ(findLastEvent("change").value.at("cell").at("item"), "i" + std::to_string(shown + 1));

    list.setScrollOffset(0.0);
    frames(3);
    clearEvents();
    click(getItemBounds(list, 0).getCenter());
    EXPECT_EQ(findLastEvent("change").value.at("checked"), false);
}

// The number of a row follows its place without giving back what a script set on the same part.
TEST_F(CollectionTest, KeepsWhatAScriptSetWhileTheIndexOfItsItemMoves) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "types": {"row": {"template": {"kind": "toggle", "part": "switch", "bind": {"checked": "on", "text": "$index"}, "height": 60}}}})");
    Collection& list = gui->getCollection("list");
    std::vector<CollectionItems::Item> items = makeItems(3);
    for (CollectionItems::Item& item : items) {
        item.fields["on"] = false;
    }

    const std::shared_ptr<CountingSource> source = show(list, items);
    CollectionCell* cell = list.findCell(1);
    ASSERT_NE(cell, nullptr);
    cell->set("switch", {{"checked", true}});
    source->insert(0, {{.id = "i0", .type = {}, .fields = {{"title", "i0"}, {"on", false}}}});
    frames(2);

    const Component* part = list.findCell(2)->findPart("switch");
    ASSERT_NE(part, nullptr);
    core::Json shown;
    part->getKindDescriptor().writePlayerValues(*part, shown);
    EXPECT_EQ(shown.at("checked"), true);
}

TEST_F(CollectionTest, AnimatesMovesInsertionsAndRemovals) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    const std::shared_ptr<CountingSource> source = show(list, makeItems(20));
    const float top = list.getBounds().y;

    // A moved item slides from where it was to its new place.
    source->move(0, 5);
    frames(2);
    const float sliding = getItemBounds(list, 5).y;
    EXPECT_GT(sliding, top);
    EXPECT_LT(sliding, top + 300.0F);
    frames(40);
    EXPECT_FLOAT_EQ(getItemBounds(list, 5).y, top + 300.0F);

    // The cell of a removed item fades out where it was before it goes back to its pool, which keeps it for the next item.
    const std::uint64_t alive = getCells().alive;
    source->remove(2);
    frames(2);
    EXPECT_GE(getCells().alive, alive);
    frames(40);
    EXPECT_LE(getCells().alive, alive + 1U);

    // Without animations an item takes its new place at once.
    gui->set("list", core::Json::parse(R"({"animateChanges": false})"));
    source->move(0, 4);
    frames(2);
    EXPECT_FLOAT_EQ(getItemBounds(list, 4).y, top + 240.0F);
    EXPECT_FLOAT_EQ(getItemBounds(list, 0).y, top);
}

// Two changes before a draw, a list that shrinks under the view and grows again, keep the view on items that exist, so the collection draws them in place.
TEST_F(CollectionTest, KeepsItsViewThroughChangesThatComeBeforeADraw) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    const std::shared_ptr<CountingSource> source = show(list, makeItems(100));
    list.setScrollOffset(1200.0);
    frames(2);

    source->assign(makeItems(2, 500));
    source->assign(makeItems(100));
    frames(3);
    EXPECT_EQ(getEngine().getError(), nullptr);
    const std::optional<std::pair<std::size_t, std::size_t>> shown = list.getVisibleRange();
    ASSERT_TRUE(shown.has_value());
    EXPECT_NE(list.findCell(shown->first), nullptr);
}

// Items that arrive while the collection is hidden show at once when it shows again, without fading in.
TEST_F(CollectionTest, ShowsTheItemsThatArrivedWhileHiddenAtOnce) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    const std::shared_ptr<CountingSource> source = show(list, makeItems(20));

    gui->set("list", core::Json::parse(R"({"visible": false})"));
    frames(2);
    source->insert(0, makeItems(1, 100));
    gui->set("list", core::Json::parse(R"({"visible": true})"));
    frames(2);
    EXPECT_FLOAT_EQ(getTextAlpha("i100"), getTextAlpha("i1"));
}

// A feed that sticks to its end and drops its first item as a new one arrives moves the new row in with the row before it, so the two never overlap while they slide.
TEST_F(CollectionTest, MovesANewItemInWithTheItemBeforeIt) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "cacheAhead": 0, "cacheBehind": 0, "stickToEnd": true, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}, "estimatedSize": 60}}})");
    Collection& list = gui->getCollection("list");
    const std::shared_ptr<CountingSource> source = show(list, makeItems(20));
    list.setScrollOffset(1.0e9);
    frames(2);
    const float bottom = list.getBounds().getBottom();
    ASSERT_FLOAT_EQ(getItemBounds(list, 19).getBottom(), bottom);

    source->insert(20, makeItems(1, 21));
    source->remove(0);

    for (int frame = 0; frame < 30; ++frame) {
        frames();
        const math::Rect2D before = getItemBounds(list, 18);
        const math::Rect2D added = getItemBounds(list, 19);
        EXPECT_FLOAT_EQ(added.y, before.getBottom()) << frame;
    }

    EXPECT_FLOAT_EQ(getItemBounds(list, 19).getBottom(), bottom);
}

// A new item between items that move away from its place waits until they leave it before it fades in, so it never shows under them.
TEST_F(CollectionTest, WaitsForTheItemsThatLeaveThePlaceOfANewItem) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    const std::shared_ptr<CountingSource> source = show(list, makeItems(20));
    source->insert(3, makeItems(1, 21));
    bool waited = false;
    for (int frame = 0; frame < 60; ++frame) {
        frames();
        const float shown = getTextAlpha("i21");
        if (getItemBounds(list, 4).y < getItemBounds(list, 3).getBottom() - 0.5F) {
            waited = true;
            EXPECT_EQ(shown, 0.0F) << frame;
        }
    }

    EXPECT_TRUE(waited);
    EXPECT_EQ(getTextAlpha("i21"), 1.0F);
}

TEST_F(CollectionTest, ReportsPartEventsWithTheirCell) {
    // clang-format off
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "layout": "grid", "lanes": 3, "types": {
        "product": {"template": {"kind": "column", "children": [
            {"kind": "label", "part": "name", "bind": {"text": "title"}},
            {"kind": "button", "part": "buy", "text": "Buy"}
        ]}}
    }})");
    // clang-format on
    Collection& list = gui->getCollection("list");
    show(list, makeItems(30));
    const CollectionCell* cell = list.findCell(2);
    ASSERT_NE(cell, nullptr);
    const Component* buy = cell->findPart("buy");
    ASSERT_NE(buy, nullptr);
    click(buy->getBounds().getCenter());
    const test::RecordedEvent& clicked = findLastEvent("click");
    EXPECT_EQ(clicked.id, "list");
    EXPECT_EQ(clicked.value.at("part"), "buy");
    EXPECT_EQ(clicked.value.at("cell").at("item"), "i3");
    EXPECT_EQ(clicked.value.at("cell").at("index"), 3);
    EXPECT_EQ(clicked.value.at("cell").at("type"), "product");
}

TEST_F(CollectionTest, ReportsEndReachedOncePerCount) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    const std::shared_ptr<CountingSource> source = show(list, makeItems(200));
    EXPECT_EQ(countEvents("startReached"), 1U);
    EXPECT_EQ(countEvents("endReached"), 0U);

    list.setScrollOffset(1.0e9);
    frames(30);
    EXPECT_EQ(countEvents("endReached"), 1U);
    EXPECT_EQ(findLastEvent("endReached").value.at("count"), 200);

    source->insert(200, makeItems(50, 1000));
    list.setScrollOffset(1.0e9);
    frames(5);
    EXPECT_EQ(countEvents("endReached"), 2U);
    EXPECT_EQ(findLastEvent("endReached").value.at("count"), 250);
}

TEST_F(CollectionTest, ReportsTheVisibleRangeAndTheEndOfAScroll) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    show(list, makeItems(1000));
    EXPECT_EQ(findLastEvent("visibleChange").value.at("first"), 1);
    EXPECT_EQ(findLastEvent("visibleChange").value.at("last"), 10);
    clearEvents();
    frames(10);
    EXPECT_TRUE(getEventNames().empty());

    list.scrollTo(99, {.align = Collection::ScrollAlign::Start, .offset = 0.0F, .animated = true});
    frames(60);
    EXPECT_EQ(findLastEvent("visibleChange").value.at("first"), 100);
    EXPECT_EQ(countEvents("scrollEnd"), 1U);
    EXPECT_EQ(findLastEvent("scrollEnd").value.at("item"), "i100");
}

// The pull counts how far the finger went past the start, so it refreshes at the same place whatever the content does past its ends, while a shorter pull and one that goes back up ask for nothing.
TEST_F(CollectionTest, PullsToRefreshWithATouchDrag) {
    for (const std::string physics : {"bounce", "stretch", "clamp"}) {
        auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "refreshable": true, "scrollPhysics": ")" + physics + R"(", "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}})");
        Collection& list = gui->getCollection("list");
        show(list, makeItems(100));
        clearEvents();
        pull(list, {40.0F, 80.0F});
        frames(60);
        pull(list, {100.0F, 200.0F, 100.0F, 20.0F});
        frames(60);
        EXPECT_EQ(countEvents("refresh"), 0U) << physics;
        EXPECT_EQ(getTop(list), 0.0F) << physics;

        // The rows rest under the ring until the app ends the refresh, and then glide back.
        pull(list, {80.0F, 160.0F, 200.0F});
        frames(60);
        EXPECT_EQ(countEvents("refresh"), 1U) << physics;
        EXPECT_GT(getTop(list), getMetric(Theme::Metric::ControlHeight)) << physics;
        gui->set("list", {{"refreshing", false}});
        frames(60);
        EXPECT_EQ(getTop(list), 0.0F) << physics;
        getUi().unmount(*gui);
    }
}

// A person who pulls a list down wants to see the news, so rows inserted at the start show there, whether the app ends the refresh before or after it inserts them.
TEST_F(CollectionTest, ShowsTheRowsThatARefreshInsertsAtItsStart) {
    for (const bool endsFirst : {false, true}) {
        auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "refreshable": true, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}})");
        Collection& list = gui->getCollection("list");
        const std::shared_ptr<CountingSource> source = show(list, makeItems(100));
        pull(list, {80.0F, 160.0F, 200.0F});
        frames(60);
        if (endsFirst) {
            gui->set("list", {{"refreshing", false}});
        }

        source->insert(0, makeItems(3, 1001));
        if (!endsFirst) {
            gui->set("list", {{"refreshing", false}});
        }

        frames(60);
        EXPECT_EQ(getTop(list), 0.0F) << endsFirst;
        EXPECT_EQ(list.getScrollOffset(), 0.0) << endsFirst;
        EXPECT_EQ(findDrawnText(getUi(), "i1001").origin.y + 180.0F, findDrawnText(getUi(), "i1").origin.y) << endsFirst;
        getUi().unmount(*gui);
    }
}

// The app refreshes by itself too, and a list away from its start keeps the rows that show where they are as the refresh begins and ends.
TEST_F(CollectionTest, KeepsTheRowsInPlaceWhileAListAwayFromItsStartRefreshes) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "refreshable": true, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}})");
    Collection& list = gui->getCollection("list");
    const std::shared_ptr<CountingSource> source = show(list, makeItems(100));
    gui->set("list", {{"refreshing", true}});
    frames(60);
    EXPECT_GT(getTop(list), 0.0F);

    list.setScrollOffset(1200.0);
    frames(5);
    const float row = getItemBounds(list, 22).y;
    source->insert(0, makeItems(3, 1001));
    gui->set("list", {{"refreshing", false}});
    frames(60);
    EXPECT_EQ(getItemBounds(list, 25).y, row);
    gui->set("list", {{"refreshing", true}});
    frames(60);
    EXPECT_EQ(getItemBounds(list, 25).y, row);
    EXPECT_NEAR(list.getScrollOffset(), 1380.0, 0.5);
}

// A list that pulls to refresh inside a page lets the page scroll back to its start first, and then the pull stretches the list instead of the page.
TEST_F(CollectionTest, PullsToRefreshInsideAPageThatIsAtItsStart) {
    // clang-format off
    auto gui = mountCollection(R"({"kind": "scroll", "id": "page", "width": 600, "height": 600, "children": [{"kind": "column", "id": "pageContent", "gap": 0, "children": [
        {"kind": "collection", "id": "list", "height": 400, "gap": 0, "scrollPhysics": "bounce", "refreshable": true, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}},
        {"kind": "spacer", "height": 1000}
    ]}]})");
    // clang-format on
    Collection& list = gui->getCollection("list");
    show(list, makeItems(100));
    const float top = getBounds(*gui, "pageContent").y;
    wheel(getBounds(*gui, "page").getMin() + math::Vec2{300.0F, 500.0F}, -100.0F, 0.0F, true);
    frames(60);
    ASSERT_NEAR(getBounds(*gui, "pageContent").y, top - 100.0F, 0.01F);

    const math::Vec2 start = list.getBounds().getCenter();
    touch(platform::Event::Type::TouchBegan, 1, start);
    for (int step = 1; step <= 10; ++step) {
        frames();
        touch(platform::Event::Type::TouchMoved, 1, start + math::Vec2{0.0F, 50.0F * static_cast<float>(step)});
    }

    frames(20);
    EXPECT_NEAR(getBounds(*gui, "pageContent").y, top, 0.01F);
    EXPECT_GT(getTop(list), 0.0F);

    touch(platform::Event::Type::TouchEnded, 1, start + math::Vec2{0.0F, 500.0F});
    frames(60);
    EXPECT_EQ(countEvents("refresh"), 1U);
    EXPECT_NEAR(getBounds(*gui, "pageContent").y, top, 0.01F);
}

// The list takes a finger in the frame that shows it past the slop and moves at once by everything the finger travelled past the slop, so it follows the finger one to one.
TEST_F(CollectionTest, FollowsAFingerOneToOnePastTheSlop) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    show(list, makeItems(1000));
    const math::Vec2 start = list.getBounds().getCenter() + math::Vec2{0.0F, 200.0F};
    const float slop = getUi().getBackend().getScrollArbiter().getDragSlop();
    touch(platform::Event::Type::TouchBegan, 1, start);
    frames(2);

    for (int step = 1; step <= 40; ++step) {
        touch(platform::Event::Type::TouchMoved, 1, start - math::Vec2{0.0F, 5.0F * static_cast<float>(step)});
        frames();
        const double travelled = std::max(0.0, 5.0 * step - slop);
        EXPECT_NEAR(list.getScrollOffset(), travelled, 0.01) << "step " << step;
    }

    touch(platform::Event::Type::TouchEnded, 1, start - math::Vec2{0.0F, 200.0F});
    frames(2);
    EXPECT_EQ(countEvents("select"), 0U);
}

// A finger that flicks past the slop and lifts before the next frame still flings the list, as a quick flick does on a phone that draws few frames.
TEST_F(CollectionTest, FlingsWithAFlickThatLiftsBeforeTheListTookIt) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    show(list, makeItems(1000));
    const math::Vec2 start = list.getBounds().getCenter() + math::Vec2{0.0F, 200.0F};
    touch(platform::Event::Type::TouchBegan, 1, start);
    frames(2);

    touch(platform::Event::Type::TouchMoved, 1, start - math::Vec2{0.0F, 100.0F});
    touch(platform::Event::Type::TouchEnded, 1, start - math::Vec2{0.0F, 100.0F});
    frames(2);
    EXPECT_GE(list.getScrollOffset(), 100.0 - getUi().getBackend().getScrollArbiter().getDragSlop());
    frames(60);
    EXPECT_GT(list.getScrollOffset(), 300.0);
    EXPECT_EQ(countEvents("select"), 0U);
}

// Two thumbs scroll a list in turns: the one that lands takes the scroll over from where it stands, without a jump, and one that stays goes on once the other lifts, and the list flings with the last one.
TEST_F(CollectionTest, GoesOnWithTheFingerThatLandsWhileAnotherScrolls) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    show(list, makeItems(1000));
    const math::Vec2 center = list.getBounds().getCenter();
    // clang-format off
    const auto drag = [this, &list](std::uint64_t id, math::Vec2 from, float distance) {
        const double before = list.getScrollOffset();
        for (int step = 1; step <= 10; ++step) {
            touch(platform::Event::Type::TouchMoved, id, from - math::Vec2{0.0F, distance * static_cast<float>(step) / 10.0F});
            frames();
        }

        frames();
        return list.getScrollOffset() - before;
    };
    // clang-format on

    const math::Vec2 first = center + math::Vec2{-100.0F, 200.0F};
    touch(platform::Event::Type::TouchBegan, 1, first);
    frames();
    EXPECT_GT(drag(1, first, 200.0F), 150.0);

    const math::Vec2 second = center + math::Vec2{100.0F, 250.0F};
    const double landed = list.getScrollOffset();
    touch(platform::Event::Type::TouchBegan, 2, second);
    frames(2);
    EXPECT_NEAR(list.getScrollOffset(), landed, 0.5);
    touch(platform::Event::Type::TouchEnded, 1, first - math::Vec2{0.0F, 200.0F});
    frames();
    EXPECT_NEAR(drag(2, second, 200.0F), 200.0, 1.0);

    const math::Vec2 third = center + math::Vec2{-100.0F, 200.0F};
    touch(platform::Event::Type::TouchBegan, 3, third);
    frames();
    EXPECT_NEAR(drag(3, third, 100.0F), 100.0, 1.0);
    const double lifted = list.getScrollOffset();
    touch(platform::Event::Type::TouchEnded, 3, third - math::Vec2{0.0F, 100.0F});
    frames(2);
    EXPECT_NEAR(list.getScrollOffset(), lifted, 0.5);
    EXPECT_NEAR(drag(2, second - math::Vec2{0.0F, 200.0F}, 100.0F), 100.0, 1.0);

    const double end = list.getScrollOffset();
    touch(platform::Event::Type::TouchEnded, 2, second - math::Vec2{0.0F, 300.0F});
    frames(30);
    EXPECT_GE(list.getScrollOffset(), end);
    EXPECT_EQ(countEvents("select"), 0U);
}

// The list goes on in the frame in which the finger lifts, so the content never stands still between the drag and its fling.
TEST_F(CollectionTest, MovesOnInTheFrameOfTheRelease) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    show(list, makeItems(1000));
    math::Vec2 place = list.getBounds().getCenter() + math::Vec2{0.0F, 250.0F};
    touch(platform::Event::Type::TouchBegan, 1, place);
    frames();
    for (int step = 0; step < 10; ++step) {
        place.y -= 30.0F;
        touch(platform::Event::Type::TouchMoved, 1, place);
        frames();
    }

    touch(platform::Event::Type::TouchEnded, 1, place);
    double last = list.getScrollOffset();
    for (int frame = 0; frame < 5; ++frame) {
        frames();
        EXPECT_GT(list.getScrollOffset() - last, 15.0) << "Frame " << frame << " after the finger lifted.";
        last = list.getScrollOffset();
    }
}

// A finger that lands on a list that glides stops it where it is, selects nothing when it lifts and drags the list back from where it landed.
TEST_F(CollectionTest, StopsItsGlideUnderAFingerThatLandsAndFollowsItBack) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    show(list, makeItems(1000));
    const math::Vec2 start = list.getBounds().getCenter() + math::Vec2{0.0F, 200.0F};
    const math::Vec2 landing = list.getBounds().getCenter() - math::Vec2{0.0F, 200.0F};

    for (std::uint64_t finger = 1; finger <= 2; ++finger) {
        touch(platform::Event::Type::TouchBegan, finger, start);
        frames(2);

        for (int step = 1; step <= 6; ++step) {
            touch(platform::Event::Type::TouchMoved, finger, start - math::Vec2{0.0F, 60.0F * static_cast<float>(step)});
            frames();
        }

        touch(platform::Event::Type::TouchEnded, finger, start - math::Vec2{0.0F, 360.0F});
        frames(5);
        const double gliding = list.getScrollOffset();
        frames();
        ASSERT_GT(list.getScrollOffset(), gliding + 10.0);

        // The first finger only taps the gliding list, and the second pulls it back down.
        touch(platform::Event::Type::TouchBegan, 10 + finger, landing);
        frames(2);
        const double caught = list.getScrollOffset();
        frames(3);
        EXPECT_DOUBLE_EQ(list.getScrollOffset(), caught);

        const int steps = finger == 1 ? 0 : 40;
        for (int step = 1; step <= steps; ++step) {
            touch(platform::Event::Type::TouchMoved, 10 + finger, landing + math::Vec2{0.0F, 5.0F * static_cast<float>(step)});
            frames();
        }

        const float pull = 5.0F * static_cast<float>(steps);

        EXPECT_NEAR(caught - list.getScrollOffset(), pull, 0.01);
        touch(platform::Event::Type::TouchEnded, 10 + finger, landing + math::Vec2{0.0F, pull});
        frames(60);
    }

    EXPECT_EQ(countEvents("select"), 0U);
}

TEST_F(CollectionTest, LeavesGesturesAcrossItsAxisToTheScrollAroundIt) {
    // clang-format off
    auto gui = mount(R"({"kind": "scroll", "id": "page", "width": 800, "height": 400, "children": [{"kind": "column", "gap": 0, "children": [
        {"kind": "spacer", "height": 150},
        {"kind": "collection", "id": "shelf", "axis": "horizontal", "width": 700, "height": 120, "gap": 0, "types": {"tile": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "width": 100}}}},
        {"kind": "spacer", "height": 1500}
    ]}]})");
    // clang-format on
    Collection& shelf = gui->getCollection("shelf");
    show(shelf, makeItems(100));
    const float top = shelf.getBounds().y;

    // The wheel and a trackpad that move up and down over the shelf scroll the page, and a sideways trackpad scrolls the shelf.
    wheel(shelf.getBounds().getCenter(), -1.0F);
    frames(60);
    EXPECT_NEAR(shelf.getBounds().y, top - 64.0F, 0.5F);
    wheel(shelf.getBounds().getCenter(), -30.0F, 0.0F, true);
    frames(60);
    EXPECT_NEAR(shelf.getBounds().y, top - 94.0F, 0.5F);
    EXPECT_DOUBLE_EQ(shelf.getScrollOffset(), 0.0);
    wheel(shelf.getBounds().getCenter(), 0.0F, -50.0F, true);
    frames(60);
    EXPECT_NEAR(shelf.getScrollOffset(), 50.0, 0.5);
    EXPECT_NEAR(shelf.getBounds().y, top - 94.0F, 0.5F);

    // A finger that drags up over the shelf scrolls the page and leaves the shelf where it was.
    const math::Vec2 start = shelf.getBounds().getCenter();
    touch(platform::Event::Type::TouchBegan, 1, start);
    frames();

    for (int step = 1; step <= 10; ++step) {
        touch(platform::Event::Type::TouchMoved, 1, start - math::Vec2{3.0F, 10.0F * static_cast<float>(step)});
        frames();
    }

    frames(20);
    touch(platform::Event::Type::TouchEnded, 1, start - math::Vec2{3.0F, 100.0F});
    frames(60);
    EXPECT_LT(shelf.getBounds().y, top - 150.0F);
    EXPECT_NEAR(shelf.getScrollOffset(), 50.0, 0.5);
    EXPECT_EQ(countEvents("select"), 0U);
}

// A shelf without a height keeps the height of its tallest cell as the person scrolls, and takes the smaller height of its cells once their text shrinks.
TEST_F(CollectionTest, ShrinksAHorizontalCollectionWithItsText) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "axis": "horizontal", "width": 1000, "types": {"tile": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}}}}})");
    Collection& list = gui->getCollection("list");
    show(list, makeItems(6));
    const float height = list.getBounds().height;

    getUi().setTextScale(2.0F);
    frames(3);
    EXPECT_GT(list.getBounds().height, height);

    getUi().setTextScale(1.0F);
    frames(3);
    EXPECT_EQ(list.getBounds().height, height);
}

// A language that changes while a list shows, for the whole app or for one of its pages, moves what lies inside the cells, which keep their rectangles.
TEST_F(CollectionTest, MirrorsTheInsideOfItsCellsOnceTheDirectionChanges) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "id": "page", "children": [
        {"kind": "collection", "id": "list", "height": 300, "types": {"tile": {"template": {"kind": "row", "children": [{"kind": "spacer", "grow": 1}, {"kind": "label", "part": "title", "bind": {"text": "title"}, "width": 100, "height": 60}]}}}}
    ]})");
    // clang-format on
    Collection& list = gui->getCollection("list");
    show(list, makeItems(3));
    const auto title = [&]() -> const math::Rect2D& { return list.findCell(0)->findPart("title")->getBounds(); };
    const math::Rect2D cell = getItemBounds(list, 0);
    ASSERT_EQ(title().getRight(), cell.getRight());

    getUi().setDirection(text::Direction::RightToLeft);
    frames(2);
    EXPECT_EQ(title().x, cell.x);

    gui->set("page", {{"direction", "leftToRight"}});
    frames(2);
    EXPECT_EQ(title().getRight(), cell.getRight());
}

TEST_F(CollectionTest, MirrorsHorizontalCollectionsInRightToLeftLayouts) {
    getUi().setDirection(text::Direction::RightToLeft);
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "axis": "horizontal", "width": 1000, "height": 100, "gap": 0, "types": {"tile": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "width": 100}}}})");
    Collection& list = gui->getCollection("list");
    show(list, makeItems(100));
    const math::Rect2D area = list.getBounds();
    EXPECT_NEAR(getItemBounds(list, 0).getRight(), area.getRight(), 0.5F);
    EXPECT_NEAR(getItemBounds(list, 1).getRight(), getItemBounds(list, 0).x, 0.5F);

    const float before = getItemBounds(list, 0).x;
    wheel(area.getCenter(), 0.0F, 1.0F);
    frames(60);
    EXPECT_GT(list.getScrollOffset(), 0.0);
    EXPECT_GT(getItemBounds(list, 2).x, before - 200.0F);

    auto grid = mountCollection(R"({"kind": "collection", "id": "list", "height": 300, "layout": "grid", "lanes": 4, "gap": 0, "types": {"tile": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}})");
    Collection& tiles = grid->getCollection("list");
    show(tiles, makeItems(20));
    EXPECT_NEAR(getItemBounds(tiles, 0).getRight(), tiles.getBounds().getRight(), 0.5F);
    EXPECT_LT(getItemBounds(tiles, 1).x, getItemBounds(tiles, 0).x);
}

TEST_F(CollectionTest, WrapsTheFocusAroundTheEnds) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "focusWrap": "vertical", "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}})");
    Collection& list = gui->getCollection("list");
    show(list, makeItems(500));
    list.focusItem(499);
    frames(60);
    showRing();
    ASSERT_EQ(getFocusedItem(), "i500");
    key(input::Key::Down);
    frames(60);
    EXPECT_EQ(getFocusedItem(), "i1");
    EXPECT_NEAR(list.getScrollOffset(), 0.0, 0.5);
    key(input::Key::Up);
    frames(60);
    EXPECT_EQ(getFocusedItem(), "i500");
}

TEST_F(CollectionTest, PagesWithPageKeysAndShoulderButtons) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    show(list, makeItems(1000));
    list.focusItem(0);
    frames(3);
    showRing();
    key(input::Key::PageDown);
    frames(40);
    EXPECT_EQ(getFocusedItem(), "i11");
    button(input::GamepadButton::RightShoulder);
    frames(40);
    EXPECT_EQ(getFocusedItem(), "i21");
    button(input::GamepadButton::LeftShoulder);
    frames(40);
    EXPECT_EQ(getFocusedItem(), "i11");
    key(input::Key::End);
    frames(60);
    EXPECT_EQ(getFocusedItem(), "i1000");
    key(input::Key::Home);
    frames(60);
    EXPECT_EQ(getFocusedItem(), "i1");
}

// The focus that a page key or a removed item leaves on a header goes on to the item after it.
TEST_F(CollectionTest, PassesTheFocusOnFromAHeaderToTheItemAfterIt) {
    // clang-format off
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "types": {
        "header": {"template": {"kind": "label", "part": "heading", "bind": {"text": "title"}, "height": 60}, "interactive": false},
        "row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}
    }})");
    // clang-format on
    Collection& list = gui->getCollection("list");
    std::vector<CollectionItems::Item> items = makeItems(100, 1, "row");
    items[0].type = "header";
    items[21].type = "header";
    const std::shared_ptr<CountingSource> source = show(list, items);

    list.focusItem(50);
    frames(40);
    showRing();
    ASSERT_EQ(getFocusedItem(), "i51");
    key(input::Key::Home);
    frames(60);
    EXPECT_EQ(getFocusedItem(), "i2");

    list.focusItem(20);
    frames(40);
    ASSERT_EQ(getFocusedItem(), "i21");
    source->remove(20);
    frames(5);
    EXPECT_EQ(getFocusedItem(), "i23");
}

// A focused item longer than the view shows its start and stays there.
TEST_F(CollectionTest, RestsAtTheStartOfAFocusedItemLongerThanTheView) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 900}}}})");
    Collection& list = gui->getCollection("list");
    show(list, makeItems(10));
    list.focusItem(1);
    frames(90);
    EXPECT_NEAR(list.getScrollOffset(), 900.0, 0.5);
    frames();
    EXPECT_NEAR(list.getScrollOffset(), 900.0, 0.5);
}

TEST_F(CollectionTest, MovesTheFocusWhenTheFocusedItemIsRemoved) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    const std::shared_ptr<CountingSource> source = show(list, makeItems(100));
    list.focusItem(19);
    frames(40);
    ASSERT_EQ(getFocusedItem(), "i20");
    source->remove(19);
    frames(3);
    EXPECT_EQ(getFocusedItem(), "i21");
}

// A row whose item gets another id, such as a sent message that the server names, stays where it is with its focus, whether the app replaces the item or hands over the whole list again, at the start of the list, at the edge of a row and in the middle of one.
TEST_F(CollectionTest, KeepsARowInItsPlaceWhenItsItemGetsAnotherId) {
    for (const bool whole : {false, true}) {
        for (const double offset : {0.0, 600.0, 630.0}) {
            auto gui = mountCollection(kRows);
            Collection& list = gui->getCollection("list");
            const std::shared_ptr<CountingSource> source = show(list, makeItems(100));
            list.setScrollOffset(offset);
            frames(3);
            const double place = list.getScrollOffset();
            const std::size_t row = list.getVisibleRange()->first;
            const float top = getItemBounds(list, row).y;

            // clang-format off
            const auto rename = [&](std::size_t index, const std::string& id) {
                const CollectionItems::Item named{.id = id, .fields = {{"title", id}}};
                if (!whole) {
                    source->replace(index, named);
                    return;
                }

                std::vector<CollectionItems::Item> items = makeItems(100);
                items[index] = named;
                source->assign(std::move(items));
            };
            // clang-format on

            rename(row, "sent");
            frames(3);
            EXPECT_DOUBLE_EQ(list.getScrollOffset(), place) << whole << ' ' << offset;
            EXPECT_EQ(list.getVisibleRange()->first, row) << whole << ' ' << offset;
            EXPECT_FLOAT_EQ(getItemBounds(list, row).y, top) << whole << ' ' << offset;

            list.focusItem(row + 3);
            frames(40);
            ASSERT_EQ(getFocusedItem(), "i" + std::to_string(row + 4));
            rename(row + 3, "named");
            frames(3);
            EXPECT_EQ(getFocusedItem(), "named") << whole << ' ' << offset;
            EXPECT_DOUBLE_EQ(list.getScrollOffset(), place) << whole << ' ' << offset;
            getUi().unmount(*gui);
        }
    }
}

TEST_F(CollectionTest, RestoresTheSavedStateById) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    show(list, makeItems(1000));
    list.setScrollOffset(400.0 * 60.0 + 25.0);
    frames(3);
    list.focusItem(404);
    frames(3);
    const Collection::State state = list.save();
    EXPECT_EQ(state.item, "i401");
    EXPECT_FLOAT_EQ(state.distance, -25.0F);
    EXPECT_EQ(state.focused, "i405");
    getUi().unmount(*gui);

    auto again = mountCollection(kRows);
    Collection& restored = again->getCollection("list");
    std::vector<CollectionItems::Item> items = makeItems(1000);
    std::ranges::reverse(items);
    show(restored, items);
    restored.restore(state);
    frames(8);
    EXPECT_NEAR(getItemBounds(restored, 599).y - restored.getBounds().y, -25.0F, 0.5F);
    EXPECT_EQ(getFocusedItem(), "i405");
}

TEST_F(CollectionTest, SnapsToTheNearestItemOnceItRests) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "snap": "item", "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}})");
    Collection& list = gui->getCollection("list");
    show(list, makeItems(100));
    wheel(list.getBounds().getCenter(), -100.0F / 64.0F);
    frames(60);
    EXPECT_NEAR(list.getScrollOffset(), 120.0, 0.5);
}

// A finger that lets go sends a list that snaps to its place in one motion, which never pauses or turns back. A short and quick swipe turns one page, a hard one no more than one, and a finger that rested before it lifted leaves the nearest page.
TEST_F(CollectionTest, LandsOnItsPlaceInOneMotionOnceAFingerLetsGo) {
    struct Swipe {
        const char* snap;
        float step;
        int rest;
        double offset;
    };

    for (const Swipe& swipe : {Swipe{"page", 25.0F, 0, 480.0}, Swipe{"page", 55.0F, 0, 480.0}, Swipe{"page", 25.0F, 10, 0.0}, Swipe{"item", 8.0F, 0, 120.0}}) {
        SCOPED_TRACE(std::string(swipe.snap) + " " + std::to_string(swipe.step) + " " + std::to_string(swipe.rest));
        auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 480, "gap": 0, "scrollPhysics": "bounce", "snap": ")" + std::string(swipe.snap) + R"(", "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 120}}}})");
        Collection& list = gui->getCollection("list");
        show(list, makeItems(100));
        math::Vec2 place = list.getBounds().getCenter() + math::Vec2{0.0F, 180.0F};
        touch(platform::Event::Type::TouchBegan, 1, place);
        frames();
        for (int move = 0; move < 6; ++move) {
            place.y -= swipe.step;
            touch(platform::Event::Type::TouchMoved, 1, place);
            frames();
        }

        frames(swipe.rest);
        touch(platform::Event::Type::TouchEnded, 1, place);
        frames();
        const double direction = swipe.offset < list.getScrollOffset() ? -1.0 : 1.0;
        double last = list.getScrollOffset();
        int frame = 0;
        while (std::fabs(last - swipe.offset) > 1.0 && frame < 60) {
            frames();
            EXPECT_GT((list.getScrollOffset() - last) * direction, 0.0) << "Frame " << ++frame << " from " << last;
            last = list.getScrollOffset();
        }

        EXPECT_LT(frame, 60);
        frames(60);
        EXPECT_NEAR(list.getScrollOffset(), swipe.offset, 0.5);
    }
}

TEST_F(CollectionTest, ScrollsWithTheThumbAndTheTrackOfItsScrollbar) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "scrollbar": true, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}, "estimatedSize": 60}}})");
    Collection& list = gui->getCollection("list");
    show(list, makeItems(1000));
    const math::Rect2D area = list.getBounds();
    const double maximum = 1000.0 * 60.0 - 600.0;

    // The thumb starts at the top of the bar on the end edge, and dragging it to the middle shows the middle of the content.
    const math::Vec2 thumb{area.getRight() - 8.0F, area.y + 10.0F};
    drag(thumb, thumb + math::Vec2{0.0F, (600.0F - 32.0F) * 0.5F});
    EXPECT_NEAR(list.getScrollOffset(), maximum * 0.5, maximum * 0.01);

    // A press on the track below the thumb moves by one view.
    const double before = list.getScrollOffset();
    click({area.getRight() - 8.0F, area.getBottom() - 10.0F});
    frames(40);
    EXPECT_NEAR(list.getScrollOffset(), before + 600.0, 1.0);
}

TEST_F(CollectionTest, RemembersTheLastFocusedItemWhenTheFocusEntersAgain) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "top", "text": "Top"},
        {"kind": "collection", "id": "list", "height": 600, "gap": 0, "rememberFocus": true, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}}]})");
    // clang-format on
    Collection& list = gui->getCollection("list");
    show(list, makeItems(100));
    list.focusItem(4);
    frames(3);
    showRing();
    ASSERT_EQ(getFocusedItem(), "i5");
    gui->command(getUi().getContext(), "top", "focus", core::Json::object());
    frames(2);
    ASSERT_TRUE(isFocused(*gui, "top"));
    key(input::Key::Down);
    EXPECT_EQ(getFocusedItem(), "i5");
}

TEST_F(CollectionTest, FocusesTheFirstItemInViewOnTheFocusCommand) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "top", "text": "Top"},
        {"kind": "collection", "id": "list", "height": 600, "gap": 0, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}}]})");
    // clang-format on
    Collection& list = gui->getCollection("list");
    show(list, makeItems(100));
    list.scrollTo(10, {.align = Collection::ScrollAlign::Start, .offset = 0.0F, .animated = false});
    frames(3);
    showRing();
    gui->command(getUi().getContext(), "list", "focus", core::Json::object());
    frames(3);
    EXPECT_EQ(getFocusedItem(), "i11");
    EXPECT_THROW(gui->command(getUi().getContext(), "list", "focus", core::Json{{"item", 1}}), std::invalid_argument);
}

TEST_F(CollectionTest, KeepsTheFocusedItemInTheMiddleWithCenterAlignment) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "focusAlign": "center", "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}})");
    Collection& list = gui->getCollection("list");
    show(list, makeItems(100));
    list.focusItem(20);
    frames(60);
    EXPECT_EQ(getFocusedItem(), "i21");
    EXPECT_NEAR(getItemBounds(list, 20).getCenter().y, list.getBounds().getCenter().y, 1.0F);
    showRing();
    key(input::Key::Down);
    frames(60);
    EXPECT_EQ(getFocusedItem(), "i22");
    EXPECT_NEAR(getItemBounds(list, 21).getCenter().y, list.getBounds().getCenter().y, 1.0F);
}

TEST_F(CollectionTest, SelectsTheFocusedItemWhenSelectionFollowsTheFocus) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "selection": "single", "selectionFollowsFocus": true, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}})");
    Collection& list = gui->getCollection("list");
    show(list, makeItems(100));
    list.focusItem(0);
    frames(3);
    showRing();
    clearEvents();
    key(input::Key::Down);
    EXPECT_EQ(findLastEvent("itemFocus").value.at("item"), "i2");
    EXPECT_EQ(findLastEvent("itemFocus").value.at("index"), 2);
    EXPECT_EQ(findLastEvent("select").value.at("item"), "i2");
    EXPECT_EQ(list.getSelected(), (std::vector<std::size_t>{1}));
}

TEST_F(CollectionTest, FitsGridLanesToTheMinimumCellSizeAndCellsToTheAspect) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 900, "layout": "grid", "minCellSize": 300, "cellAspect": 1.5, "gap": 20, "types": {"tile": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}}}}})");
    Collection& list = gui->getCollection("list");
    show(list, makeItems(40));
    const math::Rect2D area = list.getBounds();
    const float width = area.width;
    const auto lanes = static_cast<float>(static_cast<int>((width + 20.0F) / 320.0F));
    const float lane = (width - 20.0F * (lanes - 1.0F)) / lanes;
    EXPECT_NEAR(getItemBounds(list, 0).width, lane, 1.0F);
    EXPECT_NEAR(getItemBounds(list, 0).height, lane * 1.5F, 1.0F);
    EXPECT_NEAR(getItemBounds(list, static_cast<std::size_t>(lanes)).y, area.y + lane * 1.5F + 20.0F, 1.0F);
}

// A person who turns the phone goes on where they were: the item at the top of the view stays there while the grid fits more lanes, and again as it fits fewer.
TEST_F(CollectionTest, KeepsItsPlaceWhileTheLanesChange) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "width": 330, "height": 600, "layout": "grid", "minCellSize": 150, "gap": 0, "types": {"tile": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}})");
    Collection& list = gui->getCollection("list");
    show(list, makeItems(400));
    list.scrollTo(200, {.align = Collection::ScrollAlign::Start, .offset = 0.0F, .animated = false});
    frames(4);
    ASSERT_NEAR(getItemBounds(list, 200).y, list.getBounds().y, 1.0F);
    for (const float width : {640.0F, 330.0F}) {
        gui->set("list", {{"width", width}});
        frames(3);
        EXPECT_NEAR(getItemBounds(list, 200).y, list.getBounds().y, 1.0F) << width;
    }

    gui->set("list", {{"lanes", 5}, {"minCellSize", 0}});
    frames(3);
    EXPECT_NEAR(getItemBounds(list, 200).y, list.getBounds().y, 1.0F);
}

TEST_F(CollectionTest, SticksToTheEndAsItemsArrive) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "gap": 0, "stickToEnd": true, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}, "height": 60}}}})");
    Collection& list = gui->getCollection("list");
    const std::shared_ptr<CountingSource> source = show(list, makeItems(3));
    const math::Rect2D area = list.getBounds();
    EXPECT_NEAR(getItemBounds(list, 2).getBottom(), area.getBottom(), 0.5F);

    source->insert(3, makeItems(30, 100));
    frames(3);
    list.setScrollOffset(1.0e9);
    frames(3);
    source->insert(33, makeItems(5, 200));
    frames(40);
    EXPECT_NEAR(getItemBounds(list, 37).getBottom(), area.getBottom(), 0.5F);
}

TEST_F(CollectionTest, ShowsItsChildWhileItHasNoItems) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "collection", "id": "list", "height": 600, "types": {"row": {"template": {"kind": "label", "part": "title", "bind": {"text": "title"}}}},
        "children": [{"kind": "emptyState", "id": "empty", "title": "Nothing here"}]}]})");
    // clang-format on
    EXPECT_FALSE(getBounds(*gui, "empty").isEmpty());
    Collection& list = gui->getCollection("list");
    show(list, makeItems(3));
    const math::Rect2D drawn = getBounds(*gui, "empty");
    frames(2);
    EXPECT_EQ(getBounds(*gui, "empty"), drawn);
    EXPECT_NE(list.findCell(0), nullptr);
}

TEST_F(CollectionTest, AKindThatBuildsOnACollectionKeepsItsVirtualizationSelectionAndEvents) {
    getUi().getComponents().add<MarkedList>("markedList");
    auto gui = mountCollection(R"({"kind": "markedList", "id": "list", "height": 600, "cacheAhead": 0, "cacheBehind": 0, "poolSize": 4, "selection": "single"})");
    Collection& list = gui->getCollection("list");
    auto& marked = dynamic_cast<MarkedList&>(list);
    const debug::ObjectCounter::Snapshot before = getCells();
    show(list, makeItems(100000));
    EXPECT_LE(getCells().alive - before.alive, 20U);
    EXPECT_GT(marked.painted, 0U);

    click(getItemBounds(list, 0).getCenter());
    frames();
    EXPECT_EQ(findLastEvent("select").value.at("index"), 1);
    EXPECT_EQ(list.getSelected(), (std::vector<std::size_t>{0}));

    // The press that the kind takes selects nothing and reports nothing.
    clearEvents();
    click(getItemBounds(list, 1).getCenter());
    frames();
    EXPECT_EQ(marked.taken, 1U);
    EXPECT_EQ(countEvents("select"), 0U);
    EXPECT_EQ(list.getSelected(), (std::vector<std::size_t>{0}));
}

TEST_F(CollectionTest, ReportsProblemsOfTypesAndTemplates) {
    // clang-format off
    const auto problem = [this](const std::string& collection) {
        try {
            static_cast<void>(getUi().createGui(core::Json::parse(collection)));
        } catch (const std::invalid_argument& error) {
            return std::string(error.what());
        }

        return std::string("no error");
    };
    // clang-format on
    EXPECT_EQ(problem(R"({"kind": "collection"})"), "A \"collection\" needs at least one type in \"types\".");
    EXPECT_EQ(problem(R"({"kind": "collection", "types": []})"), "The property \"types\" of a \"collection\" must map type names to type definitions.");
    EXPECT_EQ(problem(R"({"kind": "collection", "types": {"row": {"estimatedSize": 4}}})"), "The type \"row\" of a \"collection\" needs a \"template\" node.");
    EXPECT_EQ(problem(R"({"kind": "collection", "types": {"row": {"template": {"kind": "label"}, "size": 4}}})"), "Unknown key \"size\" in \"collection.types.row\".");
    EXPECT_EQ(problem(R"({"kind": "collection", "types": {"row": {"template": {"kind": "label", "id": "name"}}}})"), "A node inside a collection template names itself with \"part\", not \"id\".");
    EXPECT_EQ(problem(R"({"kind": "collection", "types": {"row": {"template": {"kind": "row", "children": [{"kind": "label", "part": "a"}, {"kind": "label", "part": "a"}]}}}})"), "The part \"a\" is used more than once in the template of the type \"row\".");
    EXPECT_EQ(problem(R"({"kind": "collection", "types": {"row": {"template": {"kind": "label", "width": -3}}}})"), "The template of the type \"row\" has a problem. The property \"width\" of a \"label\" must be a non-negative number or \"auto\".");
    EXPECT_EQ(problem(R"({"kind": "collection", "types": {"row": {"template": {"kind": "label", "bind": {"text": 3}}}}})"), "The \"bind\" of a \"label\" in the template of the type \"row\" must map property names to field names.");
    EXPECT_EQ(problem(R"({"kind": "collection", "types": {"row": {"template": {"kind": "scroll"}}}})"), "The template of the type \"row\" cannot hold a \"scroll\" or a kind of collection, such as \"collection\" or \"dataGrid\".");
    EXPECT_EQ(problem(R"({"kind": "collection", "placeholder": "wait", "types": {"row": {"template": {"kind": "label"}}}})"), "The property \"placeholder\" of a \"collection\" names the type \"wait\", which it does not declare.");
    EXPECT_EQ(problem(R"({"kind": "collection", "layout": "grid", "types": {"head": {"template": {"kind": "label"}, "sticky": true}}})"), "The sticky type \"head\" of a grid collection must span the whole line.");
    EXPECT_EQ(problem(R"({"kind": "collection", "types": {"row": {"template": {"kind": "label"}, "span": 0}}})"), "The \"span\" of the type \"row\" must be a whole number from 1 to 64 or \"full\".");
    EXPECT_EQ(problem(R"({"kind": "collection", "axis": "diagonal", "types": {"row": {"template": {"kind": "label"}}}})"), "The property \"axis\" of a \"collection\" must be \"vertical\" or \"horizontal\".");
}

TEST_F(CollectionTest, RejectsItemsOfUndeclaredTypes) {
    auto gui = mountCollection(R"({"kind": "collection", "id": "list", "height": 600, "types": {"a": {"template": {"kind": "label"}}, "b": {"template": {"kind": "label"}}}})");
    Collection& list = gui->getCollection("list");
    auto source = std::make_shared<CollectionItems>();
    source->assign({{.id = "x", .type = "c", .fields = core::Json::object()}});
    EXPECT_THROW(list.setSource(source), std::invalid_argument);

    try {
        list.checkType("y", "");
        FAIL() << "An item without a type was accepted.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The item \"y\" of the collection \"list\" needs a type, because the collection declares several.");
    }

    EXPECT_THROW(list.setBinder("c", {}), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(gui->getCollection("missing")), std::invalid_argument);
}

TEST_F(CollectionTest, RunsTheBindersOfCppForNewlyBoundCellsOnly) {
    auto gui = mountCollection(kRows);
    Collection& list = gui->getCollection("list");
    std::size_t calls = 0;
    // clang-format off
    list.setBinder("row", [&calls](CollectionCell& cell, std::size_t index) {
        ++calls;
        cell.set("title", {{"text", "Row " + std::to_string(index + 1)}});
    });
    // clang-format on
    show(list, makeItems(1000));
    const std::size_t bound = calls;
    EXPECT_GE(bound, 11U);
    frames(20);
    EXPECT_EQ(calls, bound);
    CollectionCell* first = list.findCell(0);
    ASSERT_NE(first, nullptr);
    EXPECT_THROW(first->set("nothing", core::Json::object()), std::invalid_argument);

    list.scrollBy(60.0, false);
    frames(2);
    EXPECT_EQ(calls, bound + 1);

    // The rows that a jump brings show what the binder writes in the same frame, as a drag of the scroll bar through a long list does in every frame.
    for (const std::size_t row : {std::size_t{500}, std::size_t{900}, std::size_t{100}}) {
        list.scrollTo(row, {.align = Collection::ScrollAlign::Start, .offset = 0.0F, .animated = false});
        frames(1);
        EXPECT_NO_THROW(static_cast<void>(findDrawnText(getUi(), "Row " + std::to_string(row + 1)))) << row;
    }
}

} // namespace haylen::ui
