#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/CollectionSource.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/EngineTexts.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "haylen/ui/ScrollPhysics.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "haylen/ui/layout/DirectionalInsets.hpp"

namespace haylen::ui {

class CellTypes;
class CollectionCell;
class CollectionPlacement;
class Painter;
class PullToRefresh;
class Scrollbar;
class Scroller;
class SizeCache;

// Shows any number of items of several types in a list, a grid or a staggered grid that scrolls along one axis. It builds a few cells from the templates of its types, binds them to the items in view and reuses them as the player scrolls, so its cost follows the visible items, not the item count. A reorderable collection lets the player drag an item or carry it with accept to another place and reports the move, which the app makes. Its one child, such as an empty state, shows while it has no items. Indices count from zero in C++ and from one in its events.
// Kinds of plugins and of the engine, such as a data grid, build on a collection by deriving from it: they describe its properties with `describeBehavior` and `describeItems`, give it the types they generate with `setTypes`, and act on the presses and paint the cells through the hooks, while the virtualization, the pools, the selection, the focus, the scrolling and the events stay those of the collection.
class Collection : public Component {
  public:
    enum class Axis : std::uint8_t {
        Vertical,
        Horizontal,
    };

    enum class Arrangement : std::uint8_t {
        Linear,
        Grid,
        Staggered,
    };

    enum class ScrollAlign : std::uint8_t {
        Nearest,
        Start,
        Center,
        End,
    };

    enum class Selection : std::uint8_t {
        None,
        Single,
        Multiple,
    };

    enum class Snap : std::uint8_t {
        None,
        Item,
        Center,
        Page,
    };

    // How a scroll to an item places it: the edge it aligns with, how far inside that edge it stays and whether the scroll is smooth.
    struct ScrollRequest {
        ScrollAlign align = ScrollAlign::Nearest;
        float offset = 0.0F;
        bool animated = true;
    };

    // Where the collection was, by item rather than by offset, so it survives changes of the items and of their sizes: the first item in view, how far its start lies from the start of the view and the item that had the focus.
    struct State {
        std::string item;
        float distance = 0.0F;
        std::string focused;
    };

    // The item that the person pressed and its index from one, with whether it is selected now when the collection selects items, how many quick clicks in one place the press ends, 2 for a double click, and the part of the item that a kind reports, such as the column of a cell of a data grid.
    struct Selected {
        static constexpr std::string_view kName = "select";

        std::string item;
        std::size_t index = 0;
        int clicks = 1;
        std::optional<bool> selected;
        std::optional<std::string> column;

        static void describe(core::TypeBuilder<Selected>& type) {
            type.name("CollectionSelected").category(core::TypeDescriptor::Category::Event).field<&Selected::item>("item").field<&Selected::index>("index").field<&Selected::clicks>("clicks").field<&Selected::selected>("selected").field<&Selected::column>("column");
        }
    };

    // The item that took the focus and its index from one.
    struct ItemFocused {
        static constexpr std::string_view kName = "itemFocus";

        std::string item;
        std::size_t index = 0;

        static void describe(core::TypeBuilder<ItemFocused>& type) {
            type.name("CollectionItemFocused").category(core::TypeDescriptor::Category::Event).field<&ItemFocused::item>("item").field<&ItemFocused::index>("index");
        }
    };

    // The item that the person moved to another place of a reorderable collection, with the index it left and the index it goes to, both from one, which the app makes.
    struct Reordered {
        static constexpr std::string_view kName = "reorder";

        std::string item;
        std::size_t from = 0;
        std::size_t to = 0;

        static void describe(core::TypeBuilder<Reordered>& type) {
            type.name("CollectionReordered").category(core::TypeDescriptor::Category::Event).field<&Reordered::item>("item").field<&Reordered::from>("from").field<&Reordered::to>("to");
        }
    };

    // The item that the person lifted or picked up to reorder it, and its index from one.
    struct DragStarted {
        static constexpr std::string_view kName = "dragStart";

        std::string item;
        std::size_t index = 0;

        static void describe(core::TypeBuilder<DragStarted>& type) {
            type.name("CollectionDragStarted").category(core::TypeDescriptor::Category::Event).field<&DragStarted::item>("item").field<&DragStarted::index>("index");
        }
    };

    // The pull of the person past the refresh distance, which asks the app to refresh the items.
    struct Refreshed {
        static constexpr std::string_view kName = "refresh";

        static void describe(core::TypeBuilder<Refreshed>& type) {
            type.name("CollectionRefreshed").category(core::TypeDescriptor::Category::Event);
        }
    };

    // The first and last items in view, from one, after they changed.
    struct VisibleChanged {
        static constexpr std::string_view kName = "visibleChange";

        std::size_t first = 0;
        std::size_t last = 0;

        static void describe(core::TypeBuilder<VisibleChanged>& type) {
            type.name("CollectionVisibleChanged").category(core::TypeDescriptor::Category::Event).field<&VisibleChanged::first>("first").field<&VisibleChanged::last>("last");
        }
    };

    // The view came within `endThreshold` items of the last item, once for each count of items.
    struct EndReached {
        static constexpr std::string_view kName = "endReached";

        std::size_t count = 0;

        static void describe(core::TypeBuilder<EndReached>& type) {
            type.name("CollectionEndReached").category(core::TypeDescriptor::Category::Event).field<&EndReached::count>("count");
        }
    };

    // The view came within `endThreshold` items of the first item, once for each count of items.
    struct StartReached {
        static constexpr std::string_view kName = "startReached";

        std::size_t count = 0;

        static void describe(core::TypeBuilder<StartReached>& type) {
            type.name("CollectionStartReached").category(core::TypeDescriptor::Category::Event).field<&StartReached::count>("count");
        }
    };

    // The source could not bring the items from `first`, from one, which it asks for again after a pause.
    struct LoadFailed {
        static constexpr std::string_view kName = "fail";

        std::size_t first = 0;
        std::size_t count = 0;
        std::string code;
        std::string message;

        static void describe(core::TypeBuilder<LoadFailed>& type) {
            type.name("CollectionLoadFailed").category(core::TypeDescriptor::Category::Event).field<&LoadFailed::first>("first").field<&LoadFailed::count>("count").field<&LoadFailed::code>("code").field<&LoadFailed::message>("message");
        }
    };

    // The scroll came to rest, at its offset and with the first item in view.
    struct ScrollEnded {
        static constexpr std::string_view kName = "scrollEnd";

        float offset = 0.0F;
        std::string item;

        static void describe(core::TypeBuilder<ScrollEnded>& type) {
            type.name("CollectionScrollEnded").category(core::TypeDescriptor::Category::Event).field<&ScrollEnded::offset>("offset").field<&ScrollEnded::item>("item");
        }
    };

    // Fills a cell after the declared bindings each time the cell receives an item, given the cell and the index of the item. Binders run before the GUIs draw, where Lua may run.
    using Binder = std::function<void(CollectionCell& cell, std::size_t index)>;

    Collection();
    ~Collection() override;

    static void describe(KindBuilder<Collection>& builder);

    // Describes the events of a collection and the properties of its scrolling, selection, focus, refresh and changes, for a kind that builds on it.
    template <typename Kind> static void describeBehavior(KindBuilder<Kind>& builder) {
        const core::TypeDescriptor::Flags inspected{.inspect = true};
        builder.template event<Selected>().template event<ItemFocused>().template event<Reordered>().template event<DragStarted>().template event<Refreshed>().template event<LoadFailed>().template event<VisibleChanged>().template event<EndReached>().template event<StartReached>().template event<ScrollStarted>().template event<OffsetChanged>().template event<ScrollEnded>();
        builder.template property<&Collection::padding>("padding", {.invalidation = Invalidation::kLayout});
        builder.template property<&Collection::stickToEnd>("stickToEnd", {.flags = inspected});
        builder.template choice<&Collection::snap>("snap", {.flags = inspected});
        builder.template choice<&Collection::physics>("scrollPhysics", {.flags = inspected});
        builder.template property<&Collection::penScrolls>("penScrolls", {.flags = inspected});
        builder.template property<&Collection::scrollbarShown>("scrollbar", {.invalidation = Invalidation::kLayout, .flags = inspected});
        builder.template property<&Collection::cacheAhead>("cacheAhead", {.minimum = 0.0, .maximum = kMaxCache, .flags = inspected});
        builder.template property<&Collection::cacheBehind>("cacheBehind", {.minimum = 0.0, .maximum = kMaxCache, .flags = inspected});
        builder.template property<&Collection::poolSize>("poolSize", {.minimum = 0, .maximum = kMaxPool, .flags = inspected});
        builder.template choice<&Collection::selection>("selection", {.invalidation = Invalidation::kPaint, .flags = inspected});
        builder.template custom<&Collection::readSelected, &Collection::writeSelected>("selected", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility});
        builder.template property<&Collection::selectionFollowsFocus>("selectionFollowsFocus", {.flags = inspected});
        builder.template choice<&Collection::focusAlign>("focusAlign", {.flags = inspected});
        builder.template property<&Collection::rememberFocus>("rememberFocus", {.flags = inspected});
        builder.template property<&Collection::refreshable>("refreshable", {.flags = inspected});
        builder.template property<&Collection::refreshing>("refreshing", {.invalidation = Invalidation::kLayout, .flags = inspected});
        builder.template property<&Collection::endThreshold>("endThreshold", {.minimum = 0, .maximum = 10000, .flags = inspected});
        builder.template property<&Collection::animateChanges>("animateChanges", {.flags = inspected});
        builder.template property<&Collection::reorderable>("reorderable", {.flags = inspected});
    }

    // Describes the properties that choose the types of the items and how the collection lays them out, for a kind whose app gives it the types of its items.
    template <typename Kind> static void describeItems(KindBuilder<Kind>& builder) {
        const core::TypeDescriptor::Flags inspected{.inspect = true};
        const core::TypeDescriptor::Flags animated{.animate = true, .inspect = true};
        builder.template choice<&Collection::axis>("axis", {.invalidation = Invalidation::kLayout, .flags = inspected});
        builder.template choice<&Collection::arrangement>("layout", {.invalidation = Invalidation::kLayout, .flags = inspected});
        builder.template property<&Collection::lanes>("lanes", {.invalidation = Invalidation::kLayout, .minimum = 1, .maximum = kMaxLanes, .flags = inspected});
        builder.template property<&Collection::minCellSize>("minCellSize", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = 10000.0, .flags = animated});
        builder.template property<&Collection::cellAspect>("cellAspect", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = 100.0, .flags = animated});
        builder.template property<&Collection::gap>("gap", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = 10000.0, .flags = {.inspect = true}});
        builder.template custom<&Collection::readTypeDefinitions, &Collection::writeTypeDefinitions>("types", {.invalidation = Invalidation::kStructure});
        builder.template property<&Collection::placeholder>("placeholder", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility, .flags = inspected});
    }

    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return 1;
    }

    // The command `focus` keeps the focus on the focused item, or gives it to the first item in view.
    void command(Context& context, std::string_view name, const core::Json& arguments) override;
    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

    // Returns what the controls of the cell of an item edit together, which names each of them for screen readers, such as the property of a row of an inspector, or nothing.
    [[nodiscard]] virtual std::string_view getCellLabel(Context&, std::string_view) const {
        return {};
    }

    // Returns the states that a kind adds to the element of an interactive cell besides its selection, such as the open rows of a tree table.
    [[nodiscard]] virtual std::uint8_t describeCellAccessibility(const CollectionCell&) const {
        return 0;
    }

    // The list keeps the pointer from what lies under it, and a finger drags its items along its axis while they are longer than the list.
    [[nodiscard]] PointerCoverage getPointerCoverage() const noexcept override {
        return PointerCoverage::Block;
    }
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;
    [[nodiscard]] math::Insets getContentPadding(Context& context) const override;

    // Shows the items of a source, comparing them by id with the items shown before. Throws for a kind that makes the items it shows itself.
    void setSource(std::shared_ptr<CollectionSource> value);
    [[nodiscard]] const std::shared_ptr<CollectionSource>& getSource() const noexcept {
        return source;
    }

    // Registers the binder of a type, or removes it with an empty binder. Throws for a type the collection does not declare.
    void setBinder(std::string_view type, Binder binder);

    // Throws `std::invalid_argument` for an item whose type the collection does not declare, or without a type while it declares several, so a source checks its items before it changes.
    void checkType(std::string_view item, std::string_view type) const;

    [[nodiscard]] std::size_t getCount() const;
    [[nodiscard]] std::optional<std::size_t> findItem(std::string_view itemId) const;

    // The distances and offsets of the scroll methods and of a restored state must be finite, or they throw `std::invalid_argument`.
    void scrollTo(std::size_t index, const ScrollRequest& request);
    void scrollBy(double delta, bool animated);
    [[nodiscard]] double getScrollOffset() const noexcept;
    void setScrollOffset(double value);
    [[nodiscard]] double getContentLength() const noexcept;
    [[nodiscard]] float getViewportLength() const noexcept;

    // Gives the focus to an item, scrolling it in with the `focusAlign` of the collection.
    void focusItem(std::size_t index);
    [[nodiscard]] std::optional<std::size_t> getFocusedIndex() const noexcept {
        return focusedIndex;
    }

    // The first and last items that showed in the view the last time the collection drew.
    [[nodiscard]] std::optional<std::pair<std::size_t, std::size_t>> getVisibleRange() const noexcept {
        return visibleRange;
    }
    [[nodiscard]] std::vector<std::size_t> getSelected() const;
    [[nodiscard]] State save() const;
    void restore(const State& value);

    // Returns the cell that shows an item, or null while the item has none.
    [[nodiscard]] CollectionCell* findCell(std::size_t index) const noexcept;

    // Whether the collection binds cells or asks its source for the items it shows right now, such as while a page loader runs, when the app must not change or replace its items.
    [[nodiscard]] bool isBusy() const noexcept {
        return binding || requesting;
    }

  protected:
    [[nodiscard]] bool hasPreparation() const noexcept override {
        return true;
    }

    // The physics that the property `scrollPhysics` names, or nothing for the physics of the theme.
    [[nodiscard]] std::optional<ScrollPhysics> getScrollPhysics() const noexcept {
        return physics;
    }

    // Whether the kind makes the items it shows itself, such as a tree table from its property `items`, so the app gives it no source.
    [[nodiscard]] virtual bool makesItems() const noexcept {
        return false;
    }

    // Shows the items that a kind makes, comparing them by id with the items shown before.
    void showItems(std::shared_ptr<CollectionSource> value);

    // Gives the collection the types that a kind generates, such as the type of the rows of a data grid from its columns, in the form of the property `types`. They take effect as the next frame prepares the collection, and a type that an item still uses fails as the property does.
    void setTypes(core::Json definitions);

    // Returns the part of an area where the cells of a vertical collection lie across it, inside the padding and beside the lane of the scroll bar while it shows, such as the part that the header of a data grid lines its columns up with.
    [[nodiscard]] math::Rect2D getCellSpan(const Context& context, const math::Rect2D& area) const;

    // Lets a kind take a press of an interactive cell before the collection selects the item and reports it, such as the press on the arrow of a row of a tree table that opens the row, and returns whether it took the press. The point is where the pointer pressed in UI coordinates, and empty for a press of accept. The collection asks while it draws its cells, so a kind changes its items only once the collection drew.
    [[nodiscard]] virtual bool takePress(Context&, std::size_t, const math::Rect2D&, std::optional<math::Vec2>) {
        return false;
    }

    // Lets a kind paint over the surface of an interactive cell and under its parts, every frame the cell draws, such as the arrow of a row of a tree table.
    virtual void paintCell(Painter&, Context&, const CollectionCell&, const math::Rect2D&) {}

    // Lets a kind move the parts of a cell once the cell is placed and before it draws, every frame, such as the columns of a data grid that scroll sideways.
    virtual void prepareCell(Context&, CollectionCell&) {}

    // Selects an item as the selection mode says and reports it, again when the item already was selected, with the column of a kind whose cells the person selects one by one.
    void press(Context& context, std::size_t index, std::optional<std::string_view> column = std::nullopt);

    // Whether the collection selects the items that the person presses, and whether it holds an item selected.
    [[nodiscard]] bool selectsItems() const noexcept {
        return selection != Selection::None;
    }
    [[nodiscard]] bool isSelected(std::size_t index) const noexcept {
        return index < selected.size() && selected[index] != 0;
    }

    // Returns the index of an item that has a cell, by its id, without looking through every item.
    [[nodiscard]] std::optional<std::size_t> findCellIndex(std::string_view item) const;

    // Fades the cells along the edges across the axis where their content continues past them, such as the columns of a data grid that scroll sideways, by how far it continues past the start and the end.
    void setCrossScroll(double before, double after) noexcept {
        crossBefore = before;
        crossAfter = after;
    }
    void compile(const ComponentRegistry& components) override;
    void checkReplacement(const Component& replacement) const override;
    void visitHeld(const std::function<void(Component&)>& visit) const override;
    void prepare(Context& context) override;
    void completeProperties(const PropertyReader& reader) override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layoutPass, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layoutPass, const math::Rect2D& bounds) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void drawingStopped(Context& context) override;
    void mountEnded(Context& context) override;
    void saveKeptState(NodeStateStore::State& state) const override;
    void restoreKeptState(const NodeStateStore::State& state) override;

  private:
    friend class Context;

    // The label of the focus target of an interactive cell, which the element of the cell reaches too.
    static constexpr std::string_view kCellTarget = "##cell";

    // A part of the content kept in place while the items or their sizes change: an item and how far its start lies from the start of the view, or the end of the content.
    struct Hold {
        std::size_t index = 0;
        double distance = 0.0;
        bool end = false;
    };

    // A scroll to an item that aims again every frame until the item is measured and its place stops moving, or that brings back a saved distance.
    struct PendingScroll {
        std::size_t index = 0;
        ScrollRequest request;
        std::optional<double> distance;

        // The scroll follows the focus, whose item keeps clear of the fade of the edges.
        bool focused = false;
        double target = -1.0;
        int stableFrames = 0;
    };

    struct Range {
        std::size_t first = 0;
        std::size_t last = 0;
    };

    // An item the pointer lifted to reorder it, with where the press went down.
    struct Lift {
        std::size_t index = 0;
        std::string item;
        math::Vec2 start;
    };

    // The place that the items open for one that moves from an index to another, and the frames that it stays open for the app to move the item once it dropped there.
    struct Opening {
        std::size_t from = 0;
        std::size_t to = 0;
        int frames = kOpeningFrames;
    };

    class FlagScope;

    static constexpr int kMaxLanes = 64;
    static constexpr int kMaxPool = 256;
    static constexpr float kMaxCache = 4.0F;
    static constexpr int kStableFrames = 2;
    static constexpr float kSnapDelay = 0.12F;
    static constexpr float kSettleDistance = 0.5F;
    static constexpr float kScrollbarFadeDelay = 0.8F;
    static constexpr float kSlideSpeed = 14.0F;
    static constexpr int kOpeningFrames = 4;
    static constexpr float kFadeSpeed = 6.0F;
    static constexpr float kScrollbarFade = 0.4F;

    // The height of the gap that the ring of a refresh stands in and the radius of the ring, as shares of the height of a control.
    static constexpr float kRefreshRest = 1.25F;
    static constexpr float kRefreshRadius = 0.3F;
    static constexpr std::size_t kNotReported = std::numeric_limits<std::size_t>::max();

    // The types keep the definitions they were read from, which the cell templates compile without a way back.
    void readTypeDefinitions(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeTypeDefinitions(std::string_view name) const;
    void readSelected(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeSelected(std::string_view name) const;
    [[nodiscard]] std::vector<std::string> getSelectedIds() const;
    void restoreKeptPlace();

    [[nodiscard]] bool isVertical() const noexcept {
        return axis == Axis::Vertical;
    }
    [[nodiscard]] float getGap(const Context& context) const;
    [[nodiscard]] double getPaddingStart() const noexcept;
    [[nodiscard]] float getPaddingEnd() const noexcept;

    // Returns the room the cells give up across the axis to the lane of the scroll bar while it shows, the part of the lane that the padding on the side of the bar leaves.
    [[nodiscard]] float getLaneReserve(const Context& context) const;
    [[nodiscard]] float getMainLength() const noexcept;

    // How far the content scrolls, with the part of a vertical collection that the on-screen keyboard covers joined to its end.
    [[nodiscard]] double getScrollMaximum() const noexcept;
    [[nodiscard]] double getBase() const noexcept;
    [[nodiscard]] double getItemStart(std::size_t index) const;
    [[nodiscard]] double getViewStart() const noexcept;

    // Returns where an item draws, on whole pixels of the screen. The place in the content and the offset of the scroll each round on their own, so every item moves by the same pixels and the gaps between them never change while the content moves.
    [[nodiscard]] math::Rect2D getItemRect(std::size_t index) const;

    // Moves the corner of a rectangle to whole pixels.
    [[nodiscard]] math::Rect2D snapCorner(const math::Rect2D& rect) const noexcept;

    // Rounds a length of the content to the pixels of an axis in double precision, which keeps them apart in lists of any length.
    [[nodiscard]] static double roundToPixel(double value, float pixels) noexcept;
    [[nodiscard]] math::Vec2 getScrolledOffset() const noexcept;

    // Returns the first item of the first line that starts at or after an offset from the start of the first line.
    [[nodiscard]] std::size_t findFirstFrom(double offset) const;

    void rebuildTypes();
    void setEstimates(float fallback);

    // The types of items read against a table of types, the one of the collection or new ones it checks before it takes them.
    void checkType(std::string_view item, std::string_view type, const CellTypes& table) const;
    [[nodiscard]] std::uint16_t readType(std::size_t index, const CellTypes& table, std::optional<std::uint16_t> placeholderIndex) const;
    void readTypes(std::size_t first, std::size_t count, const CellTypes& table, std::optional<std::uint16_t> placeholderIndex, std::vector<std::uint16_t>& found) const;
    void applyChange(const CollectionSource::Change& change);
    [[nodiscard]] std::optional<std::size_t> mapIndex(std::size_t index, const CollectionSource::Change& change) const;
    [[nodiscard]] std::optional<std::size_t> findSuccessor(std::size_t index, const CollectionSource::Change& change, std::size_t before) const;
    void remapIndices(const CollectionSource::Change& change, std::size_t before);
    void arrangeChange(const CollectionSource::Change& change);
    [[nodiscard]] bool isStickyItem(std::size_t index) const;
    void updateStickyItems(const CollectionSource::Change& change, std::size_t first);
    void updateSpans(const CollectionSource::Change& change);
    void resolveSelection();

    void updateGeometry(Context& context, float cross);
    void ensureArranged();
    void arrangeItems();
    [[nodiscard]] std::unique_ptr<CollectionPlacement> makePlacement();
    [[nodiscard]] std::optional<Range> findWindow(float ahead, float behind) const;
    [[nodiscard]] std::optional<std::size_t> findSticky() const;
    [[nodiscard]] std::optional<Hold> findHold() const;
    void holdView();
    void restoreHold();

    void release(const std::shared_ptr<CollectionCell>& cell);
    void recycle(const std::shared_ptr<CollectionCell>& cell);
    [[nodiscard]] bool isAnimating(const CollectionCell& cell) const noexcept;
    void noteEntering(std::size_t first, std::size_t count);
    void animate(const Context& context);
    [[nodiscard]] bool isMoving() const;
    [[nodiscard]] bool isCovered(const CollectionCell& cell) const;
    void releaseOutside(const Range& window, std::optional<std::size_t> sticky);
    void bindCell(const std::shared_ptr<CollectionCell>& cell, std::size_t index, bool withBinders);
    void bindRange(std::size_t first, std::size_t last, bool withBinders);
    void runBinders();
    void measureCells(LayoutContext& cellLayout);
    void noteContentSize();

    void takeInput(Context& context);
    void followWheel(Context& context, bool underPointer);
    void followPress(Context& context, bool underPointer);
    void takeFinger(Context& context);
    [[nodiscard]] bool isMirrored() const noexcept;
    [[nodiscard]] bool pullsToRefresh() const noexcept;
    [[nodiscard]] double toOffset(double fingerMotion) const noexcept;

    // Moves the content, or the pull past its start, by the share of the finger that the collection takes in this frame, as the finger takes the collection when it `grabs`.
    void dragContent(Context& context, bool grabs);

    // Opens or closes the gap of the refresh and moves the content with it, while the rows that show keep their place wherever the person scrolled away from the start.
    void moveRefreshGap(Context& context);
    void takeRefreshGap();
    void finishDrag(Context& context);

    // Lifts the pressed item once the mouse drags it or a finger holds it, and reports where it lands.
    [[nodiscard]] bool takeLift(Context& context);
    void holdLift(Context& context);
    void finishLift(Context& context);

    // Whether the items open a place under a lifted one: along the axis of a list and in a grid whose items all take one lane.
    [[nodiscard]] bool opensPlaces() const noexcept;

    // How far an item lies from its place while the items open one, which its slide heads to.
    [[nodiscard]] math::Vec2 getOpenedOffset(std::size_t index) const;
    [[nodiscard]] std::optional<std::size_t> findItemAt(math::Vec2 point) const;

    // Picks the focused item up or drops the carried one when accept presses an interactive cell of a reorderable collection, and returns whether it did.
    [[nodiscard]] bool takeCarry(Context& context, const CollectionCell& cell);
    bool drawLifted(Context& context, ItemStack::Id reveal);
    bool drawSettling(Context& context, ItemStack::Id reveal);
    bool drawRaised(Context& context, CollectionCell& cell, const math::Rect2D& rect, ItemStack::Id reveal);
    void paintDropMark(Painter& painter, Context& context, const math::Rect2D& target, bool before) const;
    void paintCarryMarks(Painter& painter, Context& context, const CollectionCell& cell, const math::Rect2D& rect, ItemStack::Id item) const;
    void takePaging(Context& context);
    void requestScroll(std::size_t index, ScrollRequest request);

    // Scrolls smoothly to the item that takes the focus, at the alignment of the focus.
    void followFocus(std::size_t index);
    void checkFinite(double value, std::string_view what) const;
    void refreshRange();
    [[nodiscard]] double getStickyLength(std::size_t index) const;
    [[nodiscard]] double findScrollTarget(const PendingScroll& pending) const;
    void resolveScroll();
    void settle();

    // Sends the content that a finger let go in this frame to the snap place where it lands.
    void landRelease();

    // The snap place nearest to an offset, the next one from the offset of the content in a direction, below zero toward the start and above it toward the end, and the one where the content that a finger let go lands.
    [[nodiscard]] double findSnapPoint(double offset) const;
    [[nodiscard]] double findNextSnapPoint(int direction) const;
    [[nodiscard]] double findLanding() const;

    // The offset that centers the place that lies a distance along the content from the start of the first item.
    [[nodiscard]] double findCentered(double along) const;

    struct CellEdges;

    void bindWindow(Context& context);
    void drawContent(Context& context, const math::Rect2D& bounds);
    void drawCells(Context& context, const Range& window, std::optional<std::size_t> sticky, CellEdges& edges);
    [[nodiscard]] std::optional<math::Rect2D> placeSticky(std::size_t index) const;

    // Returns the part of an area of the view after a sticky item, along the axis, and how far the cells after the item went past its end.
    [[nodiscard]] math::Rect2D cutSticky(const math::Rect2D& area, const math::Rect2D& pinned) const;
    [[nodiscard]] double getPassedLength(std::size_t index, const math::Rect2D& pinned) const;
    bool drawCell(Context& context, CollectionCell& cell, const math::Rect2D& layoutRect, ItemStack::Id reveal);
    [[nodiscard]] bool drawInteractive(Context& context, CollectionCell& cell, const math::Rect2D& rect);
    void select(std::size_t index, bool value);
    void passFocusOn(Context& context, const Range& window);
    void drawProxy(Context& context, bool focusDrawn, ItemStack::Id reveal);
    void drawFaded(Context& context, CollectionCell& cell, const math::Rect2D& rect);
    void drawLeaving(Context& context);
    void drawEmpty(Context& context);
    void drawRefresh(Context& context);
    void report(Context& context);

    // The first and the last item that show, in a collection that holds items.
    [[nodiscard]] std::pair<std::size_t, std::size_t> findShown() const;

    // Tells screen readers how many items the collection has and which ones show.
    void describeItems(Context& context);
    void noticeHiddenCells(Context& context);
    void noticeReleasedCells(Context& context);

    // Describes the cell that an event of a node inside it came from, and first writes what the person changed in the node into the item of the cell, except for the events of the focus.
    [[nodiscard]] const NodeEvent::Cell& describeCell(CollectionCell& cell, const Component& component, bool notice);

    Axis axis = Axis::Vertical;
    Arrangement arrangement = Arrangement::Linear;
    int lanes = 2;
    float minCellSize = 0.0F;
    float cellAspect = 0.0F;
    std::optional<float> gap;
    DirectionalInsets padding;
    core::Json typeDefinitions;
    std::string placeholder;
    bool stickToEnd = false;
    Snap snap = Snap::None;
    std::optional<ScrollPhysics> physics;
    bool penScrolls = true;
    bool scrollbarShown = false;
    bool laneReserved = false;

    // The lengths beyond the view, in lengths of the view, where cells are bound ahead of the motion and where the cells that left the view behind it stay bound, so a scroll back shows them without binding them again.
    float cacheAhead = 0.5F;
    float cacheBehind = 0.5F;
    int poolSize = 8;
    Selection selection = Selection::None;
    std::optional<std::vector<std::string>> requestedSelection;
    std::optional<NodeStateStore::State::Place> keptPlace;
    bool selectionFollowsFocus = false;
    ScrollAlign focusAlign = ScrollAlign::Nearest;
    bool rememberFocus = false;
    bool refreshable = false;
    bool refreshing = false;
    int endThreshold = 5;
    bool animateChanges = true;
    bool reorderable = false;

    const ComponentRegistry* registry = nullptr;

    // The cell that the last event of a node inside a cell came from, whose strings keep their room for the next one.
    NodeEvent::Cell eventCell;
    std::unique_ptr<CellTypes> types;
    bool typesChanged = true;
    std::optional<std::uint16_t> placeholderType;
    std::vector<Binder> binders;
    std::shared_ptr<CollectionSource> source;
    core::ScopedConnection connection;
    core::ScopedConnection failureConnection;

    // The failures of the source that the next report hands the app.
    std::vector<LoadFailed> failures;
    std::unique_ptr<SizeCache> sizes;
    std::unique_ptr<CollectionPlacement> placement;
    std::optional<Arrangement> builtLayout;
    float estimateFallback = 0.0F;
    std::unique_ptr<Scroller> scroller;
    std::unique_ptr<PullToRefresh> pullToRefresh;

    // The height of the gap over the first row that the content lies under now, which the ring of the refresh shows in.
    double refreshGap = 0.0;
    std::unique_ptr<Scrollbar> scrollbar;
    std::vector<std::uint8_t> selected;
    std::vector<std::size_t> stickyItems;
    std::vector<std::uint16_t> spans;
    std::vector<std::uint16_t> typeScratch;
    std::vector<std::size_t> remapping;
    bool layoutDirty = true;

    // The cells that show items, in item order, the cells released since the last draw, and the cells whose binders still have to run with the copy they run from.
    std::vector<std::shared_ptr<CollectionCell>> cells;
    std::vector<std::shared_ptr<CollectionCell>> released;
    std::vector<std::shared_ptr<CollectionCell>> waiting;
    std::vector<std::shared_ptr<CollectionCell>> binderQueue;
    bool binding = false;
    bool requesting = false;

    // Cells of removed items that fade out where they were, and the ids of inserted items that fade in, which only a collection that draws keeps.
    std::vector<std::shared_ptr<CollectionCell>> leavingCells;
    std::vector<std::string> entering;
    bool drawing = false;

    math::Rect2D viewport;

    // How much of the view an edge fades where the content continues past it.
    float fadeLength = 0.0F;

    // The pixels of a UI unit along each axis.
    math::Vec2 density{};
    float keyboardCover = 0.0F;
    float crossLength = -1.0F;
    double crossBefore = 0.0;
    double crossAfter = 0.0;
    float gapLength = 0.0F;
    std::size_t laneCount = 1;
    float tallest = 0.0F;
    std::uint64_t tallestRevision = 0;

    // The length of the content and the tallest cell that the size of the collection followed when the layout last measured it.
    double reportedLength = 0.0;
    float reportedTallest = 0.0F;
    bool rightToLeft = false;
    std::uint64_t renderedFrame = 0;
    float delta = 0.0F;

    std::optional<Hold> hold;
    std::optional<PendingScroll> pendingScroll;
    bool pressed = false;
    bool dragging = false;

    // The item of the collection as an area that scrolls, as its input knew it in the last frame, which passes the flings of nested areas before the offset moves.
    ItemStack::Id scrollId = 0;
    std::string pressCandidate;
    std::string lastPressed;

    // How many quick clicks in one place the click on the cell being drawn ends, and 1 for a cell that the focus or accept chooses.
    int cellClicks = 1;
    std::optional<Lift> lift;
    std::optional<Opening> opening;

    // The item that the pointer let go of, which draws over the others until it lies in its place.
    std::string settling;
    float idle = 0.0F;
    bool moving = false;
    std::optional<double> reportedOffset;

    ItemStack::Id focusedTarget = 0;
    ItemStack::Id rememberedTarget = 0;
    std::optional<std::size_t> focusedIndex;
    std::string focusedItem;
    std::optional<std::size_t> pendingFocus;

    std::optional<std::pair<std::size_t, std::size_t>> visibleRange;
    TextValue itemsText = EngineTexts::toValue(EngineTexts::Id::ItemsShown);
    std::optional<std::pair<std::size_t, std::size_t>> describedItems;
    std::size_t describedCount = 0;
    std::size_t endReported = kNotReported;
    std::size_t startReported = kNotReported;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::Collection::ScrollAlign> : EnumTable<haylen::ui::Collection::ScrollAlign> {
    static constexpr std::array<Entry, 4> kNames{{
        {"nearest", Value::Nearest},
        {"start", Value::Start},
        {"center", Value::Center},
        {"end", Value::End},
    }};
};

template <> struct EnumNames<haylen::ui::Collection::Axis> : EnumTable<haylen::ui::Collection::Axis> {
    static constexpr std::array<Entry, 2> kNames{{{"vertical", Value::Vertical}, {"horizontal", Value::Horizontal}}};
};

template <> struct EnumNames<haylen::ui::Collection::Arrangement> : EnumTable<haylen::ui::Collection::Arrangement> {
    static constexpr std::array<Entry, 3> kNames{{{"linear", Value::Linear}, {"grid", Value::Grid}, {"staggered", Value::Staggered}}};
};

template <> struct EnumNames<haylen::ui::Collection::Selection> : EnumTable<haylen::ui::Collection::Selection> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"single", Value::Single}, {"multiple", Value::Multiple}}};
};

template <> struct EnumNames<haylen::ui::Collection::Snap> : EnumTable<haylen::ui::Collection::Snap> {
    static constexpr std::array<Entry, 4> kNames{{{"none", Value::None}, {"item", Value::Item}, {"center", Value::Center}, {"page", Value::Page}}};
};

} // namespace haylen::core
