#include "haylen/ui/Collection.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/input/Input.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/CollectionCell.hpp"
#include "haylen/ui/CollectionDiff.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/DragSession.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/Scrollbar.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/style/StyleKey.hpp"
#include "ui/PullToRefresh.hpp"
#include "ui/ScrollArbiter.hpp"
#include "ui/ScrollFade.hpp"
#include "ui/ScrollFinger.hpp"
#include "ui/ScrollFocus.hpp"
#include "ui/ScrollStretch.hpp"
#include "ui/Scroller.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/collections/CellTemplate.hpp"
#include "ui/components/collections/CellTypes.hpp"
#include "ui/components/collections/GridLayout.hpp"
#include "ui/components/collections/LinePlacement.hpp"
#include "ui/components/collections/LinearLayout.hpp"
#include "ui/components/collections/ListRow.hpp"
#include "ui/components/collections/SizeCache.hpp"
#include "ui/components/collections/StaggeredPlacement.hpp"

namespace haylen::ui {

// Raises a flag of the collection while it lives, such as while it binds cells or loads items, also when a binder or a loader fails.
class Collection::FlagScope final {
  public:
    explicit FlagScope(bool& raised) noexcept : flag(raised) {
        flag = true;
    }

    ~FlagScope() {
        flag = false;
    }

    FlagScope(const FlagScope&) = delete;
    FlagScope& operator=(const FlagScope&) = delete;

  private:
    bool& flag;
};

Collection::Collection() : sizes(std::make_unique<SizeCache>()), placement(std::make_unique<LinePlacement>(std::make_unique<LinearLayout>(), *sizes)), scroller(std::make_unique<Scroller>()), pullToRefresh(std::make_unique<PullToRefresh>()), scrollbar(std::make_unique<Scrollbar>()) {}

Collection::~Collection() = default;

void Collection::describe(KindBuilder<Collection>& builder) {
    builder.name("Collection").parts({"cell", "scrollbar"});
    describeBehavior(builder);
    describeItems(builder);
}

void Collection::readTypeDefinitions(PropertyReader& reader, std::string_view name, Invalidation what) {
    if (const core::Json* definitions = reader.take(name, what)) {
        typeDefinitions = *definitions;
    }
}

core::Json Collection::writeTypeDefinitions(std::string_view) const {
    return typeDefinitions;
}

void Collection::readSelected(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* chosen = reader.take(name, what);
    if (chosen == nullptr) {
        return;
    }

    if (!PropertyReader::isList(*chosen) || !std::ranges::all_of(*chosen, &core::Json::is_string)) {
        reader.fail(name, "must be a list of item ids");
    }

    requestedSelection.emplace();
    for (const core::Json& item : *chosen) {
        requestedSelection->push_back(item.get<std::string>());
    }
}

core::Json Collection::writeSelected(std::string_view) const {
    core::Json ids = core::Json::array();
    for (std::string& item : getSelectedIds()) {
        ids.push_back(std::move(item));
    }

    return ids;
}

// A selection that the app set and the collection did not match with its items yet reads back as it was set.
std::vector<std::string> Collection::getSelectedIds() const {
    if (requestedSelection) {
        return *requestedSelection;
    }

    std::vector<std::string> ids;
    for (std::size_t index = 0; index < selected.size(); ++index) {
        if (selected[index] != 0) {
            ids.emplace_back(source->getId(index));
        }
    }

    return ids;
}

// A collection keeps the item at the start of its view, the item with the focus and its selection for the collection that takes its place, and a place that it kept and has not shown yet stays kept.
void Collection::saveKeptState(NodeStateStore::State& state) const {
    if (keptPlace) {
        state.place = keptPlace;
    } else if (source && getCount() > 0) {
        State saved = save();
        state.place = NodeStateStore::State::Place{.item = std::move(saved.item), .distance = saved.distance, .focused = std::move(saved.focused)};
    }

    if (selection == Selection::None) {
        return;
    }

    std::vector<std::string> ids = getSelectedIds();
    if (!ids.empty()) {
        state.selection = std::move(ids);
    }
}

// A selection that the app sets for the new collection wins over the kept one, and the kept place waits until the collection has items.
void Collection::restoreKeptState(const NodeStateStore::State& state) {
    if (state.selection && !requestedSelection && selection != Selection::None) {
        requestedSelection = *state.selection;
    }

    keptPlace = state.place;
}

void Collection::restoreKeptPlace() {
    if (!keptPlace) {
        return;
    }

    const NodeStateStore::State::Place place = std::move(*keptPlace);
    keptPlace.reset();
    restore({.item = place.item, .distance = place.distance, .focused = place.focused});
}

// A change of the arrangement or of the types arranges the items again, and a change of the types, the placeholder or the layout builds the table of types again.
void Collection::completeProperties(const PropertyReader& reader) {
    const std::array<std::string_view, 9> arranging{"axis", "layout", "lanes", "minCellSize", "cellAspect", "gap", "padding", "types", "placeholder"};
    if (std::ranges::any_of(arranging, [&reader](std::string_view property) { return reader.has(property); })) {
        keepPlace();
        layoutDirty = true;
    }

    typesChanged = typesChanged || reader.has("types") || reader.has("placeholder") || reader.has("layout");
}

void Collection::compile(const ComponentRegistry& components) {
    registry = &components;

    if (!binding) {
        rebuildTypes();
    }
}

// The items of the source take the types of the replacement, so a change of the types that an item still uses fails before it applies. A kind that makes its items makes them again with its types.
void Collection::checkReplacement(const Component& replacement) const {
    if (!source || makesItems()) {
        return;
    }

    const auto& next = dynamic_cast<const Collection&>(replacement);
    std::vector<std::uint16_t> found;
    readTypes(0, source->getCount(), *next.types, next.placeholderType, found);
}

// New types replace every cell, since a cell belongs to the template it was built from, and keep the binders of the types that stay.
void Collection::rebuildTypes() {
    if (!typesChanged) {
        return;
    }

    if (typeDefinitions.is_null()) {
        throw std::invalid_argument("A \"collection\" needs at least one type in \"types\".");
    }

    auto built = std::make_unique<CellTypes>(*registry, typeDefinitions);
    std::optional<std::uint16_t> placeholderIndex;
    if (!placeholder.empty()) {
        placeholderIndex = built->find(placeholder);
        if (!placeholderIndex) {
            throw std::invalid_argument("The property \"placeholder\" of a \"collection\" names the type \"" + placeholder + "\", which it does not declare.");
        }
    }

    for (std::uint16_t type = 0; type < built->size(); ++type) {
        const CellTemplate& definition = built->get(type);
        if (arrangement != Arrangement::Linear && definition.isSticky() && definition.getSpan() != 0) {
            const std::string layoutName = arrangement == Arrangement::Grid ? "grid" : "staggered";
            throw std::invalid_argument("The sticky type \"" + definition.getName() + "\" of a " + layoutName + " collection must span the whole line.");
        }
    }

    // Every item takes a type of the new table before anything changes, so a type that an item still uses leaves the collection as it was.
    if (source) {
        readTypes(0, source->getCount(), *built, placeholderIndex, typeScratch);
    }

    std::vector<Binder> kept(built->size());
    for (std::uint16_t type = 0; types && type < types->size(); ++type) {
        if (const std::optional<std::uint16_t> found = built->find(types->get(type).getName())) {
            kept[*found] = std::move(binders[type]);
        }
    }

    cells.clear();
    released.clear();
    waiting.clear();
    leavingCells.clear();
    binders = std::move(kept);
    types = std::move(built);
    placeholderType = placeholderIndex;
    typesChanged = false;
    layoutDirty = true;
    setEstimates(estimateFallback);

    if (source) {
        sizes->assign(typeScratch);
    }
}

void Collection::setTypes(core::Json definitions) {
    keepPlace();
    typeDefinitions = std::move(definitions);
    typesChanged = true;
    layoutDirty = true;
}

void Collection::checkType(std::string_view item, std::string_view type) const {
    checkType(item, type, *types);
}

void Collection::checkType(std::string_view item, std::string_view type, const CellTypes& table) const {
    if (type.empty() && table.size() != 1) {
        throw std::invalid_argument("The item \"" + std::string(item) + "\" of the collection \"" + getId() + "\" needs a type, because the collection declares several.");
    }

    if (!type.empty() && !table.find(type)) {
        throw std::invalid_argument("The item \"" + std::string(item) + "\" of the collection \"" + getId() + "\" has the type \"" + std::string(type) + "\", which the collection does not declare.");
    }
}

// An item that did not load yet takes the placeholder type, or no type, which draws nothing in its place.
std::uint16_t Collection::readType(std::size_t index, const CellTypes& table, std::optional<std::uint16_t> placeholderIndex) const {
    const std::string_view itemId = source->getId(index);
    if (itemId.empty()) {
        return placeholderIndex.value_or(SizeCache::kNoType);
    }

    const std::string_view name = source->getType(index);
    checkType(itemId, name, table);
    return name.empty() ? 0 : *table.find(name);
}

void Collection::readTypes(std::size_t first, std::size_t count, const CellTypes& table, std::optional<std::uint16_t> placeholderIndex, std::vector<std::uint16_t>& found) const {
    found.resize(count);
    for (std::size_t offset = 0; offset < count; ++offset) {
        found[offset] = readType(first + offset, table, placeholderIndex);
    }
}

void Collection::setSource(std::shared_ptr<CollectionSource> value) {
    if (makesItems()) {
        throw std::logic_error("The \"" + std::string(getKind()) + "\" \"" + getId() + "\" shows the items of its property \"items\", so it takes no list or pages of items.");
    }

    showItems(std::move(value));
}

void Collection::showItems(std::shared_ptr<CollectionSource> value) {
    if (isBusy()) {
        throw std::logic_error("The collection \"" + getId() + "\" cannot change its items while it binds cells or loads them.");
    }

    std::vector<std::string_view> before;
    if (source) {
        before.reserve(source->getCount());
        for (std::size_t index = 0; index < source->getCount(); ++index) {
            before.push_back(source->getId(index));
        }
    }

    std::vector<std::string_view> after;
    after.reserve(value->getCount());
    for (std::size_t index = 0; index < value->getCount(); ++index) {
        after.push_back(value->getId(index));
    }

    const CollectionDiff::Result result = CollectionDiff::compare(before, after, getId());

    const std::shared_ptr<CollectionSource> previous = std::exchange(source, std::move(value));
    connection = core::ScopedConnection(source->changed.connect([this](const CollectionSource::Change& change) { applyChange(change); }));
    failureConnection = core::ScopedConnection(source->failed.connect([this](const CollectionSource::Failure& failure) { failures.push_back({.first = failure.index + 1, .count = failure.count, .code = std::string(failure.code), .message = std::string(failure.message)}); }));
    failures.clear();
    applyChange({.kind = CollectionSource::Change::Kind::Replaced, .index = 0, .count = source->getCount(), .target = 0, .previous = result.previous});
}

// Every change applies at once, so the collection, its sizes, its selection and its focus always match the source, and the view keeps the item it showed in place.
void Collection::applyChange(const CollectionSource::Change& change) {
    using Kind = CollectionSource::Change::Kind;

    if (binding) {
        throw std::logic_error("The collection \"" + getId() + "\" cannot change its items while it binds cells or loads them.");
    }

    holdView();

    for (const std::shared_ptr<CollectionCell>& cell : cells) {
        if (isAnimating(*cell) && !cell->origin) {
            cell->origin = cell->placed.getMin();
        }
    }

    const std::size_t before = sizes->size();
    const auto first = static_cast<std::ptrdiff_t>(change.index);
    const auto count = static_cast<std::ptrdiff_t>(change.count);
    switch (change.kind) {
    case Kind::Inserted:
        readTypes(change.index, change.count, *types, placeholderType, typeScratch);
        sizes->insert(change.index, typeScratch);
        selected.insert(selected.begin() + first, change.count, 0);
        noteEntering(change.index, change.count);
        break;
    case Kind::Removed:
        sizes->erase(change.index, change.count);
        selected.erase(selected.begin() + first, selected.begin() + first + count);
        break;
    case Kind::Moved:
        sizes->move(change.index, change.target);

        if (change.index < change.target) {
            std::rotate(selected.begin() + first, selected.begin() + first + 1, selected.begin() + static_cast<std::ptrdiff_t>(change.target) + 1);
        } else {
            std::rotate(selected.begin() + static_cast<std::ptrdiff_t>(change.target), selected.begin() + first, selected.begin() + first + 1);
        }

        break;
    case Kind::Changed:
    case Kind::Exchanged:
        for (std::size_t index = change.index; index < change.index + change.count; ++index) {
            const std::uint16_t type = readType(index, *types, placeholderType);
            layoutDirty = layoutDirty || type != sizes->getType(index);
            sizes->setType(index, type);
            if (change.kind == Kind::Exchanged) {
                selected[index] = 0;
            }
        }

        break;
    case Kind::Replaced: {
        // Types that changed with the items build with the new items, since the old types may lack a type of the new items and the new types one of the old items.
        if (typesChanged) {
            rebuildTypes();
        } else {
            readTypes(0, change.previous.size(), *types, placeholderType, typeScratch);
            sizes->remap(change.previous, typeScratch);
        }

        std::vector<std::uint8_t> next(change.previous.size(), 0);
        remapping.assign(before, CollectionSource::Change::kNew);
        for (std::size_t index = 0; index < change.previous.size(); ++index) {
            if (change.previous[index] != CollectionSource::Change::kNew) {
                next[index] = selected[change.previous[index]];
                remapping[change.previous[index]] = index;
            }
        }

        selected = std::move(next);

        for (std::size_t index = 0; index < change.previous.size(); ++index) {
            if (change.previous[index] == CollectionSource::Change::kNew) {
                noteEntering(index, 1);
            }
        }

        layoutDirty = true;
        break;
    }
    }

    remapIndices(change, before);

    if (!layoutDirty && change.kind != Kind::Changed && change.kind != Kind::Exchanged) {
        arrangeChange(change);
    }
}

// The sticky items, the spans and the lines follow an insertion, a removal or a move from the first item it changed, so the lines before it stay as they are.
void Collection::arrangeChange(const CollectionSource::Change& change) {
    using Kind = CollectionSource::Change::Kind;
    const std::size_t first = change.kind == Kind::Moved ? std::min(change.index, change.target) : change.index;
    updateStickyItems(change, first);
    updateSpans(change);

    const std::size_t count = sizes->size();
    if (count == 0) {
        layoutDirty = true;
        return;
    }

    placement->arrangeFrom({.count = count, .crossLength = std::max(0.0F, crossLength), .gap = gapLength, .lanes = laneCount, .spans = spans}, first);
    scroller->setRange(getScrollMaximum(), getMainLength());
}

bool Collection::isStickyItem(std::size_t index) const {
    const std::uint16_t type = sizes->getType(index);
    return type != SizeCache::kNoType && types->get(type).isSticky();
}

void Collection::updateStickyItems(const CollectionSource::Change& change, std::size_t first) {
    using Kind = CollectionSource::Change::Kind;
    const auto from = std::ranges::lower_bound(stickyItems, first);
    if (change.kind == Kind::Inserted) {
        for (auto entry = from; entry != stickyItems.end(); ++entry) {
            *entry += change.count;
        }

        auto position = from;
        for (std::size_t index = change.index; index < change.index + change.count; ++index) {
            if (isStickyItem(index)) {
                position = std::next(stickyItems.insert(position, index));
            }
        }
    } else if (change.kind == Kind::Removed) {
        const auto removed = std::ranges::lower_bound(stickyItems, change.index + change.count);
        const auto kept = stickyItems.erase(from, removed);
        for (auto entry = kept; entry != stickyItems.end(); ++entry) {
            *entry -= change.count;
        }
    } else {
        const std::size_t last = std::max(change.index, change.target);
        stickyItems.erase(from, std::ranges::upper_bound(stickyItems, last));
        auto position = std::ranges::lower_bound(stickyItems, first);
        for (std::size_t index = first; index <= last; ++index) {
            if (isStickyItem(index)) {
                position = std::next(stickyItems.insert(position, index));
            }
        }
    }
}

// The spans of a grid, which only a grid with spanning types keeps, follow the items they belong to.
void Collection::updateSpans(const CollectionSource::Change& change) {
    using Kind = CollectionSource::Change::Kind;
    if (spans.empty()) {
        return;
    }

    const auto start = spans.begin() + static_cast<std::ptrdiff_t>(change.index);
    if (change.kind == Kind::Inserted) {
        spans.insert(start, change.count, 1);
        for (std::size_t index = change.index; index < change.index + change.count; ++index) {
            const std::uint16_t type = sizes->getType(index);
            spans[index] = type == SizeCache::kNoType ? 1 : types->get(type).getSpan();
        }
    } else if (change.kind == Kind::Removed) {
        spans.erase(start, start + static_cast<std::ptrdiff_t>(change.count));
    } else if (change.index < change.target) {
        std::rotate(start, start + 1, spans.begin() + static_cast<std::ptrdiff_t>(change.target) + 1);
    } else {
        std::rotate(spans.begin() + static_cast<std::ptrdiff_t>(change.target), start, start + 1);
    }
}

std::optional<std::size_t> Collection::mapIndex(std::size_t index, const CollectionSource::Change& change) const {
    using Kind = CollectionSource::Change::Kind;
    switch (change.kind) {
    case Kind::Inserted:
        return index >= change.index ? index + change.count : index;
    case Kind::Removed:
        if (index < change.index) {
            return index;
        }

        if (index >= change.index + change.count) {
            return index - change.count;
        }

        return std::nullopt;
    case Kind::Moved:
        if (index == change.index) {
            return change.target;
        }

        if (change.index < change.target && index > change.index && index <= change.target) {
            return index - 1;
        }

        if (change.target < change.index && index >= change.target && index < change.index) {
            return index + 1;
        }

        return index;
    case Kind::Changed:
    case Kind::Exchanged:
        return index;
    case Kind::Replaced:
        return index < remapping.size() && remapping[index] != CollectionSource::Change::kNew ? std::optional<std::size_t>(remapping[index]) : std::nullopt;
    }

    return index;
}

// The item that takes the place of one that left lies as many places before the next item that stayed as the one that left did, such as the item that came in for it, or is that next item where nothing came.
std::optional<std::size_t> Collection::findSuccessor(std::size_t index, const CollectionSource::Change& change, std::size_t before) const {
    std::optional<std::size_t> earlier;
    std::size_t first = index;
    while (!earlier && first > 0) {
        --first;
        earlier = mapIndex(first, change);
    }

    const std::size_t lowest = earlier ? *earlier + 1 : 0;
    for (std::size_t next = index + 1; next < before; ++next) {
        if (const std::optional<std::size_t> later = mapIndex(next, change)) {
            const std::size_t places = next - index;
            return *later < lowest ? *later : std::max(lowest, *later > places ? *later - places : 0);
        }
    }

    return earlier ? std::optional<std::size_t>(std::min(*earlier + (index - first), sizes->size() - 1)) : std::nullopt;
}

// Cells follow their items, and a cell whose item left or changed its type goes back to its pool. The focus of an item that left passes to the item that takes its place, and the view moves there only when it showed the item.
void Collection::remapIndices(const CollectionSource::Change& change, std::size_t before) {
    using Kind = CollectionSource::Change::Kind;
    const std::size_t count = sizes->size();
    const std::size_t end = change.index + change.count;
    // clang-format off
    const auto isExchanged = [&](std::size_t index) { return change.kind == Kind::Exchanged && index >= change.index && index < end; };
    std::erase_if(cells, [&](const std::shared_ptr<CollectionCell>& cell) {
        if (isExchanged(cell->index)) {
            release(cell);
            return true;
        }

        const std::optional<std::size_t> index = mapIndex(cell->index, change);
        if (!index || sizes->getType(*index) == SizeCache::kNoType || &types->get(sizes->getType(*index)) != &cell->type) {
            if (cell->origin && cell->placed.intersects(viewport)) {
                cell->index = CollectionCell::kNoIndex;
                cell->waiting = false;
                ++cell->generation;
                leavingCells.push_back(cell);
            } else {
                release(cell);
            }

            return true;
        }

        const bool changedHere = change.kind == Kind::Changed && cell->index >= change.index && cell->index < end;
        cell->stale = cell->stale || changedHere || change.kind == Kind::Replaced;
        if (*index != cell->index) {
            cell->type.bindIndex(*cell, *index);
        }

        return false;
    });
    // clang-format on

    std::ranges::sort(cells, {}, [](const std::shared_ptr<CollectionCell>& cell) { return cell->index; });

    if (pendingFocus) {
        pendingFocus = mapIndex(*pendingFocus, change);
    }

    opening.reset();
    if (lift) {
        const std::optional<std::size_t> index = isExchanged(lift->index) ? std::nullopt : mapIndex(lift->index, change);
        if (index) {
            lift->index = *index;
        } else {
            lift.reset();
        }
    }

    if (pendingScroll) {
        const std::optional<std::size_t> index = mapIndex(pendingScroll->index, change);
        if (index) {
            pendingScroll->index = *index;
        } else {
            pendingScroll.reset();
        }
    }

    // A held item that moves or leaves gives its place to the item that takes it, so the view stays where it was.
    const bool holdsFocus = hold && !hold->end && focusedIndex == hold->index;
    if (hold && !hold->end) {
        const bool moved = change.kind == Kind::Moved && hold->index == change.index;
        std::optional<std::size_t> index = moved ? hold->index : mapIndex(hold->index, change);
        if (!index) {
            index = findSuccessor(hold->index, change, before);
        }

        if (index) {
            hold->index = *index;
        } else {
            hold.reset();
        }
    }

    if (focusedIndex) {
        const std::size_t old = *focusedIndex;
        const bool exchanged = isExchanged(old);
        focusedIndex = exchanged ? std::nullopt : mapIndex(old, change);
        if (!focusedIndex && count > 0) {
            pendingFocus = exchanged ? old : findSuccessor(old, change, before).value_or(std::min(old, count - 1));
            if (holdsFocus && !exchanged) {
                focusItem(*pendingFocus);
            }
        }
    }
}

// A selection the app sets replaces the one the player made, matched by id in one pass over the items.
void Collection::resolveSelection() {
    if (!requestedSelection || !source) {
        return;
    }

    std::vector<std::string> ids = std::move(*requestedSelection);
    requestedSelection.reset();
    std::ranges::sort(ids);

    for (std::size_t index = 0; index < selected.size(); ++index) {
        select(index, std::ranges::binary_search(ids, source->getId(index)));
    }
}

float Collection::getGap(const Context& context) const {
    return gap.value_or(context.getMetric(Theme::Metric::ItemSpacing));
}

double Collection::getPaddingStart() const noexcept {
    const math::Insets insets = padding.resolve(rightToLeft);
    if (isVertical()) {
        return insets.top + refreshGap;
    }

    return rightToLeft ? insets.right : insets.left;
}

float Collection::getPaddingEnd() const noexcept {
    const math::Insets insets = padding.resolve(rightToLeft);
    if (isVertical()) {
        return insets.bottom;
    }

    return rightToLeft ? insets.left : insets.right;
}

float Collection::getLaneReserve(const Context& context) const {
    if (!laneReserved) {
        return 0.0F;
    }

    const math::Insets insets = padding.resolve(context.isRightToLeft());
    const float edge = isVertical() ? (context.isRightToLeft() ? insets.left : insets.right) : insets.bottom;
    return Scrollbar::getReserve(context, edge, !isVertical());
}

math::Rect2D Collection::getCellSpan(const Context& context, const math::Rect2D& area) const {
    const math::Insets insets = padding.resolve(context.isRightToLeft());
    const float reserve = getLaneReserve(context);
    const float start = insets.left + (context.isRightToLeft() ? reserve : 0.0F);
    return {area.x + start, area.y, std::max(0.0F, area.width - insets.left - insets.right - reserve), area.height};
}

float Collection::getMainLength() const noexcept {
    return isVertical() ? viewport.height : viewport.width;
}

double Collection::getScrollMaximum() const noexcept {
    // The gap of a refresh scrolls away even over content that fits the view.
    return std::max(getContentLength() + keyboardCover - getMainLength(), refreshGap);
}

std::size_t Collection::getCount() const {
    return sizes->size();
}

double Collection::getContentLength() const noexcept {
    return sizes->size() == 0 ? 0.0 : getPaddingStart() + placement->getTotal() + getPaddingEnd();
}

float Collection::getViewportLength() const noexcept {
    return getMainLength();
}

// Short content of a collection that sticks to its end lies against the end of the view, as the newest messages of a chat do.
double Collection::getBase() const noexcept {
    return stickToEnd ? std::max(0.0, static_cast<double>(getMainLength()) - getContentLength()) : 0.0;
}

double Collection::getItemStart(std::size_t index) const {
    return getPaddingStart() + placement->getOffset(index);
}

double Collection::getViewStart() const noexcept {
    return ScrollStretch::getShownOffset(*scroller) - getBase() - getPaddingStart();
}

void Collection::updateGeometry(Context& context, float cross) {
    const float fallback = context.getMetric(Theme::Metric::ListRowHeight);
    const float spacing = getGap(context);
    if (fallback != estimateFallback || cross != crossLength || spacing != gapLength) {
        keepPlace();
    }

    rebuildTypes();
    if (fallback != estimateFallback) {
        setEstimates(fallback);
    }

    if (cross != crossLength || spacing != gapLength) {
        crossLength = cross;
        gapLength = spacing;
        sizes->markStale();
        layoutDirty = true;
    }

    ensureArranged();
}

// The estimates follow the table of types at once, so every type that an item takes has its estimate before the next arrangement.
void Collection::setEstimates(float fallback) {
    std::vector<float> declared(types->size());
    for (std::uint16_t type = 0; type < types->size(); ++type) {
        declared[type] = types->get(type).getEstimatedSize();
    }

    sizes->setEstimates(declared, fallback);
    estimateFallback = fallback;
}

// The lengths that the frame measured place the items they move first, so an estimate that they moved arranges every item from those lengths.
void Collection::ensureArranged() {
    placement->settle();
    if (layoutDirty || sizes->needsArrange()) {
        arrangeItems();
    }
}

// Grid cells that do not span the whole line take their length from the aspect ratio when it is set, so they need no measuring, while the cells of a staggered grid keep their own lengths.
void Collection::arrangeItems() {
    if (builtLayout != arrangement) {
        placement = makePlacement();
        builtLayout = arrangement;
    }

    const std::size_t count = sizes->size();
    const float cross = std::max(0.0F, crossLength);
    laneCount = 1;
    if (arrangement != Arrangement::Linear) {
        laneCount = minCellSize > 0.0F ? GridLayout::fitLanes(cross, minCellSize, gapLength) : static_cast<std::size_t>(lanes);
    }

    const auto lanesAcross = static_cast<float>(laneCount);
    const float laneLength = std::max(0.0F, (cross - gapLength * (lanesAcross - 1.0F)) / lanesAcross);

    bool spanned = false;
    for (std::uint16_t type = 0; type < types->size(); ++type) {
        const std::uint16_t span = types->get(type).getSpan();
        spanned = spanned || (arrangement != Arrangement::Linear && span != 1);
        std::optional<float> fixed;
        if (arrangement == Arrangement::Grid && cellAspect > 0.0F && span != 0) {
            const auto spanLanes = static_cast<float>(std::min<std::size_t>(span, laneCount));
            fixed = (laneLength * spanLanes + gapLength * (spanLanes - 1.0F)) * cellAspect;
        }

        sizes->setFixedLength(type, fixed);
    }

    spans.clear();
    stickyItems.clear();

    if (spanned) {
        spans.resize(count, 1);
    }

    for (std::size_t index = 0; index < count; ++index) {
        const std::uint16_t type = sizes->getType(index);
        if (type == SizeCache::kNoType) {
            continue;
        }

        if (spanned) {
            spans[index] = types->get(type).getSpan();
        }

        if (types->get(type).isSticky()) {
            stickyItems.push_back(index);
        }
    }

    placement->arrange({.count = count, .crossLength = cross, .gap = gapLength, .lanes = laneCount, .spans = spans});
    layoutDirty = false;
    scroller->setRange(getScrollMaximum(), getMainLength());
}

std::unique_ptr<CollectionPlacement> Collection::makePlacement() {
    switch (arrangement) {
    case Arrangement::Linear:
        return std::make_unique<LinePlacement>(std::make_unique<LinearLayout>(), *sizes);
    case Arrangement::Grid:
        return std::make_unique<LinePlacement>(std::make_unique<GridLayout>(), *sizes);
    case Arrangement::Staggered:
        break;
    }

    return std::make_unique<StaggeredPlacement>(*sizes);
}

std::size_t Collection::findFirstFrom(double offset) const {
    return placement->findFirstFrom(offset, kSettleDistance);
}

// The cells move back by the offset along the main axis, and toward the right end of a mirrored row.
math::Vec2 Collection::getScrolledOffset() const noexcept {
    const auto offset = static_cast<float>(scroller->getOffset());
    if (isVertical()) {
        return {0.0F, offset};
    }

    return {rightToLeft ? -offset : offset, 0.0F};
}

// A grid without pixels, such as that of a frame before it has a screen, leaves the value as it is.
double Collection::roundToPixel(double value, float pixels) noexcept {
    return pixels > 0.0F ? std::round(value * pixels) / pixels : value;
}

math::Rect2D Collection::snapCorner(const math::Rect2D& rect) const noexcept {
    return {LayoutContext::roundTo(rect.x, density.x), LayoutContext::roundTo(rect.y, density.y), rect.width, rect.height};
}

// Vertical cells take the width of their slot, and horizontal ones lie along the axis from the start of the reading direction, with the lanes of a vertical grid filled from the start side too.
math::Rect2D Collection::getItemRect(std::size_t index) const {
    const float pixels = isVertical() ? density.y : density.x;
    const double start = getBase() + getPaddingStart() + placement->getOffset(index);
    const auto main = static_cast<float>(roundToPixel(start, pixels) - roundToPixel(ScrollStretch::getShownOffset(*scroller), pixels));
    const float length = placement->getExtent(index);
    const CollectionLayout::Slot slot = placement->getSlot(index);
    const math::Insets insets = padding.resolve(rightToLeft);
    if (isVertical()) {
        const float cross = rightToLeft ? viewport.getRight() - insets.right - slot.crossStart - slot.crossLength : viewport.x + insets.left + slot.crossStart;
        return snapCorner({cross, viewport.y + main, slot.crossLength, length});
    }

    const float along = rightToLeft ? viewport.getRight() - main - length : viewport.x + main;
    return snapCorner({along, viewport.y + insets.top + slot.crossStart, length, slot.crossLength});
}

// The window holds the items in view and the next places on each side, a line or the next item of every lane, so the next item in every direction is always a real focus target, the places around the focused item while it lies within a view of them, as it does while a scroll follows the focus, the length ahead of the motion and the length behind it. A collection at rest counts the end of its content as ahead.
std::optional<Collection::Range> Collection::findWindow(float ahead, float behind) const {
    if (getCount() == 0) {
        return std::nullopt;
    }

    const double start = getViewStart();
    const double end = start + getMainLength() - kSettleDistance;
    const double velocity = scroller->getVelocity();
    const bool backward = velocity < 0.0;
    const CollectionPlacement::Range shown = placement->findRange(start - (backward ? ahead : behind), end + (backward ? behind : ahead));
    CollectionPlacement::Range window = placement->widen(shown);
    if (focusedIndex && *focusedIndex < sizes->size()) {
        const double place = placement->getOffset(*focusedIndex);
        if (place >= start - getMainLength() && place <= end + getMainLength()) {
            const CollectionPlacement::Range around = placement->widen({.first = *focusedIndex, .last = *focusedIndex});
            window.first = std::min(window.first, around.first);
            window.last = std::max(window.last, around.last);
        }
    }

    return Range{.first = window.first, .last = window.last};
}

// The current sticky item is the last one that starts before the start of the view.
std::optional<std::size_t> Collection::findSticky() const {
    if (stickyItems.empty()) {
        return std::nullopt;
    }

    const double start = getViewStart();
    const auto after = std::ranges::upper_bound(stickyItems, start, {}, [this](std::size_t index) { return placement->getOffset(index); });
    if (after == stickyItems.begin()) {
        return std::nullopt;
    }

    const std::size_t item = *(after - 1);
    return placement->getOffset(item) < start ? std::optional<std::size_t>(item) : std::nullopt;
}

std::optional<Collection::Hold> Collection::findHold() const {
    if (getCount() == 0 || renderedFrame == 0) {
        return std::nullopt;
    }

    if (stickToEnd && scroller->getOffset() >= scroller->getMaximum() - kSettleDistance) {
        return Hold{.index = 0, .distance = 0.0, .end = true};
    }

    // A list that refreshes at its start stays there, so what the refresh inserts shows under the ring. The gap still tells of a refresh that the app ended before it inserted.
    if (pullsToRefresh() && (refreshing || refreshGap > 0.0) && scroller->getOffset() <= kSettleDistance) {
        return std::nullopt;
    }

    // The hold prefers the focused item, then the first measured item in view, so an item that grows when it is measured for the first time grows away from what the player already saw.
    const CollectionPlacement::Range shown = placement->findRange(getViewStart(), getViewStart() + getMainLength() - kSettleDistance);
    std::size_t index = shown.first;
    for (std::size_t item = shown.first; item <= shown.last; ++item) {
        if (sizes->isMeasured(item)) {
            index = item;
            break;
        }
    }

    if (focusedIndex && *focusedIndex < sizes->size() && getItemRect(*focusedIndex).intersects(viewport)) {
        index = *focusedIndex;
    }

    return Hold{.index = index, .distance = getItemStart(index) - scroller->getOffset(), .end = false};
}

// The lines of an earlier change that did not arrange yet still name the items it removed, so they arrange before the view finds the item it holds.
void Collection::holdView() {
    if (hold) {
        return;
    }

    if (renderedFrame > 0) {
        ensureArranged();
    }

    hold = findHold();
}

// The view holds its item also while the lines move for another reason than the items, such as a grid that fits more lanes once the person turns the phone. The lines still stand as they drew, so nothing arranges here.
void Collection::keepPlace() {
    if (!hold && renderedFrame > 0 && !layoutDirty && !sizes->needsArrange()) {
        hold = findHold();
    }
}

void Collection::restoreHold() {
    if (!hold) {
        return;
    }

    const Hold kept = *std::exchange(hold, std::nullopt);
    scroller->setRange(getScrollMaximum(), getMainLength());
    if (kept.end) {
        scroller->shift(scroller->getMaximum() - scroller->getOffset());
    } else if (kept.index < sizes->size()) {
        scroller->shift(getItemStart(kept.index) - kept.distance - scroller->getOffset());
    }
}

// A released cell shows no item anymore, so a handle of its item reads as stale.
void Collection::release(const std::shared_ptr<CollectionCell>& cell) {
    cell->index = CollectionCell::kNoIndex;
    cell->waiting = false;
    cell->origin.reset();
    ++cell->generation;
    types->release(cell);
    released.push_back(cell);
}

// A cell that faded out, or stops fading because the collection stops drawing, goes back to the pool of its type.
void Collection::recycle(const std::shared_ptr<CollectionCell>& cell) {
    cell->opacity = 1.0F;
    types->release(cell);
    released.push_back(cell);
}

// Only the cells that drew in the last frame of a collection that animates its changes move or fade, so changes out of view or while it is hidden apply at once.
bool Collection::isAnimating(const CollectionCell& cell) const noexcept {
    return animateChanges && renderedFrame > 0 && cell.root->drawnFrame == renderedFrame;
}

// Items inserted near the cells that show fade in once they are bound, and items far from them simply appear, so a whole new list costs nothing more.
void Collection::noteEntering(std::size_t first, std::size_t count) {
    if (!animateChanges || cells.empty() || !drawing) {
        return;
    }

    const std::size_t low = cells.front()->index == CollectionCell::kNoIndex ? 0 : cells.front()->index;
    const std::size_t high = low + cells.size();
    for (std::size_t index = std::max(first, low); index < first + count && index <= high; ++index) {
        entering.emplace_back(source->getId(index));
    }
}

// The content that glides, a scroll that aims at an item, a snap that waits for the content to rest and cells that slide or fade keep the frames coming.
bool Collection::isMoving() const {
    if (scroller->isMoving() || pullToRefresh->isMoving() || pendingScroll || !leavingCells.empty() || (opening && !lift) || (snap != ScrollSnap::None && !dragging && idle < kSnapDelay)) {
        return true;
    }

    return std::ranges::any_of(cells, [this](const std::shared_ptr<CollectionCell>& cell) { return cell->slide != getOpenedOffset(cell->index) || cell->opacity < 1.0F; });
}

// Moved cells slide from where they drew before the change to their new place, or beside the place that opens for a lifted item, new cells fade in, and the cells of removed items fade out and go back to their pools. A new cell never shows under a cell that moves: it takes the slide of the cell before it, so a block of cells that moves carries it along, such as a feed whose rows move up as a row arrives at its end, and it fades in only once no moving cell covers its place.
void Collection::animate(const Context& context) {
    if (opening && !lift && --opening->frames < 0) {
        opening.reset();
    }

    const bool still = !animateChanges || context.getConditions().has(StyleKey::Condition::ReducedMotion);
    const float decay = still ? 0.0F : std::exp(-kSlideSpeed * delta);
    const double far = getMainLength() * 2.0;
    const std::optional<std::size_t> sticky = findSticky();
    for (const std::shared_ptr<CollectionCell>& cell : cells) {
        if (cell->origin) {
            // The current sticky item draws at the start of the view and not at its place in the content, so a change of the items moves it only when that place moves.
            const math::Rect2D place = getItemRect(cell->index);
            const math::Rect2D shown = cell->index == sticky ? placeSticky(cell->index).value_or(place) : place;
            const math::Vec2 offset = *cell->origin - shown.getMin();
            cell->slide = std::fabs(offset.x) < far && std::fabs(offset.y) < far ? offset : math::Vec2{};
            cell->origin.reset();
        } else {
            const math::Vec2 rest = getOpenedOffset(cell->index);
            const math::Vec2 left = (cell->slide - rest) * decay;
            const bool settled = std::fabs(left.x) < kSettleDistance && std::fabs(left.y) < kSettleDistance;
            cell->slide = settled ? rest : rest + left;
        }
    }

    for (std::size_t position = 1; position < cells.size(); ++position) {
        CollectionCell& cell = *cells[position];
        const CollectionCell& before = *cells[position - 1];
        if (before.index + 1 == cell.index && std::ranges::find(entering, cell.item) != entering.end()) {
            cell.slide = before.slide;
        }
    }

    for (const std::shared_ptr<CollectionCell>& cell : cells) {
        if (cell->opacity < 1.0F && !isCovered(*cell)) {
            cell->opacity = std::min(1.0F, cell->opacity + delta * kFadeSpeed);
        }
    }

    // clang-format off
    std::erase_if(leavingCells, [this](const std::shared_ptr<CollectionCell>& cell) {
        cell->opacity -= delta * kFadeSpeed;
        if (cell->opacity > 0.0F) {
            return false;
        }

        recycle(cell);
        return true;
    });
    // clang-format on

    entering.clear();
}

// A cell that slides covers the place where another cell draws when the two overlap by more than the distance a slide settles within.
bool Collection::isCovered(const CollectionCell& cell) const {
    const math::Rect2D place = getItemRect(cell.index).translated(cell.slide);
    for (const std::shared_ptr<CollectionCell>& other : cells) {
        if (other.get() == &cell || (other->slide.x == 0.0F && other->slide.y == 0.0F)) {
            continue;
        }

        const math::Rect2D drawn = getItemRect(other->index).translated(other->slide);
        const math::Rect2D shared = place.intersection(drawn);
        if (shared.width > kSettleDistance && shared.height > kSettleDistance) {
            return true;
        }
    }

    return false;
}

// Cells a place beyond the window stay bound, so a player who turns back rebinds nothing, and so do the current sticky item and the item that waits for the focus.
void Collection::releaseOutside(const Range& window, std::optional<std::size_t> sticky) {
    const CollectionPlacement::Range held = placement->widen({.first = window.first, .last = window.last});
    // clang-format off
    std::erase_if(cells, [&](const std::shared_ptr<CollectionCell>& cell) {
        const bool kept = (cell->index >= held.first && cell->index <= held.last) || cell->index == sticky || cell->index == pendingFocus || (lift && cell->index == lift->index);
        if (!kept) {
            release(cell);
        }

        return !kept;
    });
    // clang-format on
}

void Collection::bindCell(const std::shared_ptr<CollectionCell>& cell, std::size_t index) {
    const std::uint16_t type = sizes->getType(index);
    const bool rebinding = cell->index == index;
    cell->type.bind(*cell, *source, index, selection != Selection::None && selected[index] != 0);

    if (!rebinding) {
        cell->slide = getOpenedOffset(index);
        cell->origin.reset();
        cell->opacity = std::ranges::find(entering, cell->item) != entering.end() ? 0.0F : 1.0F;
    }

    cell->waiting = static_cast<bool>(binders[type]);
    if (cell->waiting) {
        waiting.push_back(cell);
    }
}

// Items in the range without a cell take one of their type, from its pool or built from its template.
void Collection::bindRange(std::size_t first, std::size_t last) {
    auto position = std::ranges::lower_bound(cells, first, {}, [](const std::shared_ptr<CollectionCell>& cell) { return cell->index; });
    for (std::size_t index = first; index <= last; ++index) {
        if (position != cells.end() && (*position)->index == index) {
            const std::shared_ptr<CollectionCell>& cell = *position;
            if (cell->stale) {
                bindCell(cell, index);
            }

            ++position;
            continue;
        }

        const std::uint16_t type = sizes->getType(index);
        if (type == SizeCache::kNoType) {
            continue;
        }

        std::shared_ptr<CollectionCell> cell = types->acquire(type);
        bindCell(cell, index);
        position = cells.insert(position, std::move(cell)) + 1;
    }
}

// Binders run from a copy of the waiting cells, so a binder never runs while the collection walks its own cells, and a cell that moved on to another item meanwhile skips the binder of the old one. Each binder runs from a copy of itself, since a binder may replace or remove the binders.
void Collection::runBinders() {
    binderQueue.swap(waiting);
    for (const std::shared_ptr<CollectionCell>& cell : binderQueue) {
        if (cell->waiting && cell->index != CollectionCell::kNoIndex) {
            cell->waiting = false;
            if (const Binder binder = binders[sizes->getType(cell->index)]) {
                binder(*cell, cell->index);
            }
        }
    }

    binderQueue.clear();
}

// Every bound cell measures every frame, which the layout cache of a cell answers until something in it changes, and a length that changed moves the lines after it.
void Collection::measureCells(LayoutContext& cellLayout) {
    float tallestShown = 0.0F;
    for (const std::shared_ptr<CollectionCell>& cell : cells) {
        const std::size_t index = cell->index;
        if (cell->waiting || sizes->isFixed(index)) {
            continue;
        }

        const float available = isVertical() ? placement->getSlot(index).crossLength : Constraints::kUnbounded;
        const math::Vec2 size = cell->root->measure(cellLayout, Constraints::forWidth(available));
        if (!isVertical()) {
            tallestShown = std::max(tallestShown, size.y);
        }

        placement->measure(index, isVertical() ? size.y : size.x);
    }

    // The heights measured in another theme or at another text scale say nothing about the cells of now.
    if (tallestShown > 0.0F) {
        const bool same = std::exchange(tallestRevision, cellLayout.getRevision()) == cellLayout.getRevision();
        tallest = same ? std::max(tallest, tallestShown) : tallestShown;
    }
}

void Collection::visitHeld(const std::function<void(Component&)>& visit) const {
    for (const auto* held : {&cells, &released, &leavingCells}) {
        for (const std::shared_ptr<CollectionCell>& cell : *held) {
            visit(*cell->root);
        }
    }

    if (types) {
        types->forEachPooled([&visit](const CollectionCell& cell) { visit(*cell.root); });
    }
}

void Collection::prepare(Context& context) {
    if (!source || renderedFrame == 0 || renderedFrame + 1 != context.getFrame()) {
        return;
    }

    rebuildTypes();
    resolveSelection();
    ensureArranged();
    scroller->setPhysics(context.getScrollPhysics(physics, true), context.getScrollPhysics(physics, false), snap != ScrollSnap::None, true);
    scroller->setScreen(context.getBackend().getPointsPerUnit(), context.getBackend().getFlingLimits());
    ScrollFinger::passFlings(context.getBackend().getScrollArbiter(), *scroller, scrollId, isMirrored(), context.getDeltaSeconds());
    landRelease();
    scroller->update(context.getDeltaSeconds());

    // Pages may arrive at once, which changes the items before the window binds, while the app may not replace the source that loads them. The cells ahead bind before they show, and the cells behind stay as they are until they leave the length behind.
    const float ahead = cacheAhead * getMainLength();
    const float behind = cacheBehind * getMainLength();
    if (const std::optional<Range> window = findWindow(ahead, 0.0F)) {
        {
            const FlagScope scope(requesting);
            source->request(window->first, window->last - window->first + 1);
        }

        ensureArranged();
    }

    const std::optional<Range> window = findWindow(ahead, 0.0F);
    if (!window) {
        return;
    }

    const std::optional<std::size_t> sticky = findSticky();
    releaseOutside(*findWindow(ahead, behind), sticky);
    {
        const FlagScope scope(binding);
        bindRange(window->first, window->last);

        if (sticky) {
            bindRange(*sticky, *sticky);
        }

        runBinders();
    }

    types->trim(static_cast<std::size_t>(poolSize));
}

math::Insets Collection::getContentPadding(Context& context) const {
    return getStylePadding() + padding.resolve(context.isRightToLeft());
}

// A vertical collection is as long as its content, within its size bounds, and a horizontal one is as tall as the tallest cell it has measured, which never shrinks until the theme, the fonts, the text scale or the writing of the UI changes.
math::Vec2 Collection::measureContent(LayoutContext& layoutPass, const Constraints& constraints) {
    Context& context = layoutPass.getContext();
    const float availableWidth = constraints.getAvailableWidth();
    const bool bounded = availableWidth < Constraints::kUnbounded;
    auto placeholders = getLayoutChildren();
    const bool showsPlaceholder = getCount() == 0 && !placeholders.empty();
    if (!showsPlaceholder && isVertical() && bounded && types) {
        updateGeometry(context, std::max(0.0F, availableWidth - padding.getHorizontal() - getLaneReserve(context)));
    }

    reportedLength = std::max(0.0, getContentLength() - refreshGap);
    reportedTallest = tallest;
    if (showsPlaceholder) {
        return placeholders.front()->measure(layoutPass, Constraints::forWidth(availableWidth));
    }

    if (isVertical()) {
        return {bounded ? availableWidth : 0.0F, static_cast<float>(reportedLength)};
    }

    const float height = (tallest > 0.0F ? tallest : context.getMetric(Theme::Metric::ListRowHeight)) + padding.getVertical() + getLaneReserve(context);
    return {static_cast<float>(reportedLength), height};
}

// The child that shows while the collection has no items fills it, and lies in place for the frame the last item leaves.
void Collection::arrangeContent(LayoutContext& layoutPass, const math::Rect2D& bounds) {
    auto placeholders = getLayoutChildren();
    if (!placeholders.empty()) {
        placeholders.front()->arrange(layoutPass, bounds);
    }
}

// The cells learn their lengths only as the collection draws, so content of another length or a taller cell lays the collection out again from the next frame, when its size follows its content.
void Collection::noteContentSize() {
    const double length = std::max(0.0, getContentLength() - refreshGap);
    if (length == reportedLength && tallest == reportedTallest) {
        return;
    }

    reportedLength = length;
    reportedTallest = tallest;
    invalidateLayout();
}

GestureInterest Collection::getGestureInterest(const PointerEvent&) const {
    const bool scrolls = scroller->getMaximum() > 0.0;
    return {.dragSource = reorderable, .scrollsHorizontally = !isVertical() && scrolls, .scrollsVertically = isVertical() && (scrolls || refreshable), .gliding = scroller->isGliding(), .penScrolls = penScrolls};
}

void Collection::render(Context& context, const math::Rect2D& bounds) {
    renderedFrame = context.getFrame();
    drawing = true;
    delta = context.getDeltaSeconds();
    viewport = bounds;
    density = context.getBackend().getDensity();
    fadeLength = ScrollFade::getLength(context, bounds, !isVertical());
    keyboardCover = isVertical() ? context.getBackend().getKeyboardCover(bounds) : 0.0F;
    rightToLeft = context.isRightToLeft();
    context.getFocus().beginCollection(bounds, !isVertical(), rememberFocus ? rememberedTarget : 0);
    updateGeometry(context, (isVertical() ? bounds.width - padding.getHorizontal() : bounds.height - padding.getVertical()) - getLaneReserve(context));
    scroller->setRange(getScrollMaximum(), getMainLength());

    if (getCount() == 0) {
        laneReserved = false;
        moveRefreshGap(context);
        if (pullsToRefresh()) {
            takeInput(context);
        }

        animate(context);
        if (isMoving()) {
            context.requestFrame();
        }

        context.pushClip(bounds);
        context.pushTranslation({0.0F, static_cast<float>(refreshGap - scroller->getOffset())});
        drawEmpty(context);
        context.popTranslation();
        drawLeaving(context);
        drawRefresh(context);
        context.popClip();
        report(context);
        noticeHiddenCells(context);
        noteContentSize();
        return;
    }

    restoreKeptPlace();
    resolveSelection();
    restoreHold();
    moveRefreshGap(context);
    takeInput(context);
    takePaging(context);
    resolveScroll();
    bindWindow(context);
    types->trim(static_cast<std::size_t>(poolSize));
    settle();
    animate(context);
    if (isMoving()) {
        context.requestFrame();
    }

    drawContent(context, bounds);
    report(context);
    noticeHiddenCells(context);
    noteContentSize();
}

// Cells measured for the first time move the lines after them, so the view holds the item it shows while the window settles. Cells that a jump left behind go to the pools first, so the new items reuse them. The binders of the items that a jump, a drag of the scroll bar or the first frame of the collection brings run here, so no row draws empty for a frame, and their code may change properties but not the items.
void Collection::bindWindow(Context& context) {
    // The focus that the app asked for while the collection was empty lands on the first item that comes.
    if (getCount() > 0 && takeFocusRequest()) {
        focusItem(0);
    }

    LayoutContext cellLayout(context);
    for (int pass = 0; pass < 2; ++pass) {
        holdView();
        const std::optional<std::size_t> sticky = findSticky();
        releaseOutside(*findWindow(cacheAhead * getMainLength(), cacheBehind * getMainLength()), sticky);
        const std::optional<Range> window = findWindow(0.0F, 0.0F);
        {
            const FlagScope scope(binding);
            bindRange(window->first, window->last);

            if (sticky) {
                bindRange(*sticky, *sticky);
            }

            if (pendingFocus && *pendingFocus < getCount()) {
                bindRange(*pendingFocus, *pendingFocus);
            }

            if (lift) {
                bindRange(lift->index, lift->index);
            }

            runBinders();
        }

        measureCells(cellLayout);
        ensureArranged();
        restoreHold();
    }
}

// How the cells of a frame meet the edges of the view. The items fade toward both edges, while a sticky item and those that come to take its place fade at the end alone, since they rest whole at the start. A sticky item without a background or glass of its own ends the items at its edge, where their fade starts, and the others keep them passing under it.
struct Collection::CellEdges {
    std::optional<math::Rect2D> pinned;
    std::optional<math::Rect2D> after;
    std::optional<Backend::Fade> items;
    std::optional<Backend::Fade> headers;
    const Backend::Fade* current = nullptr;

    void fade(Backend& backend, const std::optional<Backend::Fade>& next) {
        const Backend::Fade* wanted = next ? &*next : nullptr;
        if (wanted == current) {
            return;
        }

        if (current != nullptr) {
            backend.popFade();
        }

        current = wanted;
        if (wanted != nullptr) {
            backend.pushFade(*wanted);
        }
    }
};

// The bar shows once the cells left its lane, from the frame after the content grew longer than the view, and the lane goes the frame after the content fits again. The bar takes the pointer in its lane before the cells do, which draw only outside it.
void Collection::drawContent(Context& context, const math::Rect2D& bounds) {
    const std::optional<Range> window = findWindow(0.0F, 0.0F);
    const std::optional<std::size_t> sticky = findSticky();
    const bool overflowing = scrollbarShown && scroller->getMaximum() > 0.0;
    const bool barShown = overflowing && laneReserved;
    laneReserved = overflowing;
    const math::Rect2D cellArea = barShown ? Scrollbar::getContentBox(context, bounds, bounds, !isVertical()) : bounds;
    const bool mirrored = isMirrored();

    context.pushClip(bounds);
    const std::optional<double> dragged = barShown ? scrollbar->interact(context, bounds, !isVertical(), mirrored, scroller->getOffset(), scroller->getMaximum(), getMainLength()) : std::nullopt;
    context.pushClip(cellArea);
    context.getAccessibility().clipChildren(context, getScrolledOffset());
    describeItems(context);

    // A mirrored collection starts at its right end, so the content past its left edge is what its offset has not reached yet.
    const double shown = std::clamp(scroller->getOffset(), 0.0, scroller->getMaximum());
    const double rest = scroller->getMaximum() - shown;
    CellEdges edges;
    if (sticky) {
        edges.pinned = placeSticky(*sticky);
    }

    if (edges.pinned) {
        const CollectionCell& cell = *findCell(*sticky);
        const ResolvedStyle::Part& look = cell.root->getStyle().getNode();
        edges.after = look.hasBackground() || look.backdrop ? std::nullopt : std::optional(cutSticky(cellArea, edges.pinned->translated(cell.slide)));
    }

    edges.items = ScrollFade::place(context, cellArea, !isVertical(), mirrored ? rest : shown, mirrored ? shown : rest);
    edges.headers = ScrollFade::place(context, cellArea, !isVertical(), mirrored ? rest : 0.0, mirrored ? 0.0 : rest);
    const bool crossFaded = ScrollFade::begin(context, cellArea, isVertical(), rightToLeft ? crossAfter : crossBefore, rightToLeft ? crossBefore : crossAfter);
    const bool stretched = ScrollStretch::begin(context, *scroller, cellArea, !isVertical(), mirrored);
    if (edges.after) {
        const double passed = getPassedLength(*sticky, *edges.pinned);
        edges.items = ScrollFade::place(context, *edges.after, !isVertical(), mirrored ? rest : passed, mirrored ? passed : rest);
    }

    const std::size_t firstTarget = context.getFocus().getTargetCount();
    drawCells(context, *window, sticky, edges);

    if (stretched) {
        ScrollStretch::end(context);
    }

    drawRefresh(context);

    if (crossFaded) {
        ScrollFade::end(context);
    }

    context.popClip();

    if (barShown) {
        const bool touch = context.getInput().getLastDevice() == input::InputDevice::Touch;
        const float fading = std::clamp(1.0F - (idle - kScrollbarFadeDelay) / kScrollbarFade, 0.0F, 1.0F);
        DrawList& bar = context.getFrameDrawList();
        Painter painter(bar);
        Scrollbar::paintLook(painter, context, scrollbar->getLook({}, touch ? fading : 1.0F));
        context.play(bar);
    }

    context.popClip();
    const ScrollFocus::Area area{.id = scrollId, .view = cellArea, .firstTarget = firstTarget, .horizontal = !isVertical(), .mirrored = mirrored};
    if (ScrollFocus::reveal(context, *scroller, area)) {
        pendingScroll.reset();
        idle = 0.0F;
    }

    ScrollFocus::add(context, *scroller, area);

    if (dragged) {
        scroller->jumpTo(*dragged);
        pendingScroll.reset();
        idle = 0.0F;
    }
}

// The wheel moves the collection along its axis while its gesture belongs to it, and a finger that drags along its axis takes over from the control it pressed, unless that control edits text.
void Collection::takeInput(Context& context) {
    const std::optional<math::Vec2> pointer = context.getBackend().getPointer().getPosition();
    const bool underPointer = getPointerState().isOver() && pointer && viewport.contains(*pointer);
    idle += delta;
    scrollId = context.getId(this);
    followWheel(context, underPointer);
    if (ScrollFocus::follow(context, *scroller, scrollId, isMirrored())) {
        pendingScroll.reset();
        idle = 0.0F;
    }

    followPress(context, underPointer);
}

// A mirrored collection starts at its right end, so its offset counts from there while the wheel counts from the left.
void Collection::followWheel(Context& context, bool underPointer) {
    const bool mirrored = isMirrored();
    const double position = mirrored ? scroller->getMaximum() - scroller->getOffset() : scroller->getOffset();
    const Context::WheelScroll wheel = context.takeWheel(context.getId(this), viewport, !isVertical(), position, scroller->getMaximum(), underPointer);
    scroller->follow(wheel, mirrored ? 1.0 : -1.0);
    landRelease();

    if (wheel.motion != Context::WheelScroll::Motion::None) {
        pendingScroll.reset();
        idle = 0.0F;
    }

    // An item that the player drags near an end of the view scrolls it, the lifted item of the collection as well as an item of drag and drop.
    const float edge = context.takeEdgeScroll(context.getId(this), viewport, !isVertical(), position, scroller->getMaximum());
    if (edge != 0.0F) {
        scroller->jumpTo(scroller->getOffset() + static_cast<double>(mirrored ? -edge : edge));
        pendingScroll.reset();
        idle = 0.0F;
    }
}

// A press that lets go drops what the collection carries, a long press lifts an item of a reorderable collection, and a finger that drags along the axis scrolls it.
void Collection::followPress(Context& context, bool underPointer) {
    ScrollArbiter& arbiter = context.getBackend().getScrollArbiter();
    const ScrollArbiter::Press& press = arbiter.getPress();

    // A finger that lands on content that glides stops it where it is and drags it from there, as the content of a touch screen does.
    if (press.began) {
        pressed = underPointer;
        dragging = false;
        pressCandidate.clear();

        if (pressed && press.touch && scroller->isGliding()) {
            scroller->stop();
            pendingScroll.reset();
            arbiter.catchDrag(context.getId(this), viewport, !isVertical(), ScrollFinger::getRoom(*scroller, isMirrored(), pullsToRefresh(), pullToRefresh->getPull()));
        }
    }

    // A mouse that drags an item and lets go between two frames lifts it in the frame of the release, and the item drops where the mouse let go in the next one.
    if (press.lifted && !press.touch && reorderable && pressed && !dragging && !lift && takeLift(context)) {
        if (lift) {
            context.getDrag().release(context.getDrag().getPosition());
            context.requestFrame();
        }

        pressed = false;
        return;
    }

    // A finger that flicks past the slop and lifts before the list took it takes the list as it lifts, so the list still flings.
    if (!press.down) {
        if (press.lifted && pressed && press.touch && !dragging && !lift) {
            takeFinger(context);
        }

        if (lift) {
            finishLift(context);
        }

        if (dragging) {
            finishDrag(context);
        }

        pressed = false;
        pressCandidate.clear();
        return;
    }

    if (lift) {
        holdLift(context);
        return;
    }

    if (reorderable && pressed && !dragging && takeLift(context)) {
        return;
    }

    if (!pressed || !press.touch) {
        return;
    }

    if (!dragging) {
        takeFinger(context);
        return;
    }

    dragContent(context, false);
}

// A list that pulls to refresh takes the finger even while all its items show. The content catches up with the finger at once, and a field being edited keeps editing while the finger scrolls the list, while any other item lets the finger go.
void Collection::takeFinger(Context& context) {
    ScrollArbiter& arbiter = context.getBackend().getScrollArbiter();
    const ScrollArbiter::DragRoom room = ScrollFinger::getRoom(*scroller, isMirrored(), pullsToRefresh(), pullToRefresh->getPull());
    if ((scroller->getMaximum() <= 0.0 && !room.pulls) || !arbiter.takeDrag(context.getId(this), viewport, !isVertical(), room, getPointerState().hasWonScroll(!isVertical()))) {
        return;
    }

    if (context.getItems().getActive() != 0 && !context.getBackend().isEditingText()) {
        context.getItems().clearActive();
    }

    dragging = true;
    pendingScroll.reset();

    dragContent(context, true);
}

// The arbiter counts the pull as room before the start, so a finger that goes back closes it before the areas around the collection move.
void Collection::dragContent(Context& context, bool grabs) {
    ScrollArbiter& arbiter = context.getBackend().getScrollArbiter();
    const ScrollArbiter::DragShare share = arbiter.takeDragShare(context.getId(this), ScrollFinger::getRoom(*scroller, isMirrored(), pullsToRefresh(), pullToRefresh->getPull()));
    const double speed = toOffset(ScrollFinger::getSpeed(arbiter.getPress(), !isVertical()));
    const double travel = toOffset(share.distance);
    const double moved = pullsToRefresh() ? pullToRefresh->take(scroller->getRoom().start, travel) : travel;
    const double kept = pullToRefresh->getPull() > 0.0 ? 0.0 : speed;
    if (grabs) {
        scroller->grab(moved, kept, share.chained);
    } else {
        scroller->drag(moved, kept, share.chained);
    }

    takeRefreshGap();
    idle = 0.0F;
}

void Collection::moveRefreshGap(Context& context) {
    if (!pullsToRefresh()) {
        pullToRefresh->reset();
        takeRefreshGap();
        return;
    }

    const float rest = context.getMetric(Theme::Metric::ControlHeight) * kRefreshRest;
    const float ring = context.getMetric(Theme::Metric::ControlHeight) * kRefreshRadius * 2.0F;
    pullToRefresh->setRange(context.getMetric(Theme::Metric::RefreshDistance), rest, ring, getMainLength(), context.getConditions().has(StyleKey::Condition::ReducedMotion));
    pullToRefresh->update(context.getDeltaSeconds(), refreshing, dragging);
    takeRefreshGap();
}

// A gap that opens over a list away from its start pushes the content without moving what shows, and one that closes takes the room above the view first, so only a list at its start glides.
void Collection::takeRefreshGap() {
    const double next = pullToRefresh->getGap();
    const double change = next - refreshGap;
    if (change == 0.0) {
        return;
    }

    const double offset = scroller->getOffset();
    const double shift = change > 0.0 ? (offset > kSettleDistance ? change : 0.0) : -std::min(-change, std::max(0.0, offset));
    if (change < 0.0) {
        scroller->shift(shift);
    }

    refreshGap = next;
    scroller->setRange(getScrollMaximum(), getMainLength());
    if (change > 0.0 && shift > 0.0) {
        scroller->shift(shift);
    }
}

bool Collection::pullsToRefresh() const noexcept {
    return refreshable && isVertical();
}

// A finger that moves up or to the left moves the offset forward, and a mirrored list moves its offset the way the finger moves.
bool Collection::isMirrored() const noexcept {
    return !isVertical() && rightToLeft;
}

double Collection::toOffset(double fingerMotion) const noexcept {
    return ScrollFinger::toOffset(fingerMotion, isMirrored());
}

// The gesture arena gives the press on an item of a reorderable collection to the lift once the mouse drags it past the slop or a finger holds it still for a long press, so the press never taps the item.
bool Collection::takeLift(Context& context) {
    const std::optional<PointerState::Press>& press = getPointerState().getPress();
    const std::optional<std::size_t> index = pressCandidate.empty() ? std::nullopt : findCellIndex(pressCandidate);
    if (!index || !press || press->cancelled || press->won != GestureArena::Gesture::DragSource) {
        return false;
    }

    const CollectionCell& cell = *findCell(*index);
    lift = Lift{.index = *index, .item = cell.item, .start = press->start};
    settling.clear();
    pressCandidate.clear();
    pendingScroll.reset();
    holdLift(context);
    context.emit(*this, DragStarted{.item = lift->item, .index = lift->index + 1});
    return true;
}

// The drag of the UI keeps the item in the hand while the content scrolls under it, until the person puts it back. A list moves its item along its axis alone.
void Collection::holdLift(Context& context) {
    const math::Vec2 pointer = context.getBackend().getPointer().getLastPosition();
    math::Vec2 position = pointer;
    if (arrangement == Arrangement::Linear) {
        (isVertical() ? position.x : position.y) = isVertical() ? lift->start.x : lift->start.y;
    }

    const math::Vec2 home = getItemRect(lift->index).getMin();
    opening.reset();
    if (!context.getDrag().hold(*this, {.source = getId(), .item = lift->item}, {.backend = context.getBackend(), .start = lift->start, .position = position, .home = home})) {
        finishLift(context);
        return;
    }

    context.carryItem();
    if (const std::optional<std::size_t> target = findItemAt(pointer); target && *target != lift->index) {
        opening = Opening{.from = lift->index, .to = *target};
    }
}

// The item slides from the hand into the place that opened for it, which stays open until the app moved the item. An item over its own place, or whose press the system cancelled, slides back.
void Collection::finishLift(Context& context) {
    DragSession& drag = context.getDrag();
    const Lift lifted = *std::exchange(lift, std::nullopt);
    if (CollectionCell* cell = findCell(lifted.index)) {
        cell->slide = drag.findOffset(*this, lifted.item).value_or(math::Vec2{});
        settling = lifted.item;
    }

    if (!opening || !drag.isDropping()) {
        opening.reset();
        return;
    }

    context.emit(*this, Reordered{.item = lifted.item, .from = opening->from + 1, .to = opening->to + 1});
    drag.takeDrop();
}

bool Collection::opensPlaces() const noexcept {
    return arrangement == Arrangement::Linear || (arrangement == Arrangement::Grid && spans.empty());
}

// The items between the two places move by the room of the item that leaves in a list, and to the place of their neighbor in a grid. The item that dropped lies in the place that they left. A sticky item at the start of the view stays there.
math::Vec2 Collection::getOpenedOffset(std::size_t index) const {
    if (!opening || !opensPlaces()) {
        return {};
    }

    const auto [from, to, frames] = *opening;
    const bool forward = from < to;
    const bool between = forward ? index > from && index <= to : index >= to && index < from;
    if ((!between && index != from) || (index == from && lift) || index == findSticky()) {
        return {};
    }

    const math::Rect2D home = getItemRect(index);
    if (arrangement == Arrangement::Grid) {
        const std::size_t taken = index == from ? to : (forward ? index - 1 : index + 1);
        return getItemRect(taken).getMin() - home.getMin();
    }

    if (index != from) {
        const float room = placement->getExtent(from) + gapLength;
        const float moved = forward != isMirrored() ? -room : room;
        return isVertical() ? math::Vec2{0.0F, moved} : math::Vec2{moved, 0.0F};
    }

    const math::Rect2D place = getItemRect(to);
    const bool atEnd = forward != isMirrored();
    return isVertical() ? math::Vec2{0.0F, (atEnd ? place.getBottom() - home.height : place.y) - home.y} : math::Vec2{(atEnd ? place.getRight() - home.width : place.x) - home.x, 0.0F};
}

// Returns the item under a point, or the item nearest to it along its line or its lane, where the point lies across the axis from the start of the cells in the reading direction.
std::optional<std::size_t> Collection::findItemAt(math::Vec2 point) const {
    if (getCount() == 0) {
        return std::nullopt;
    }

    const math::Insets insets = padding.resolve(rightToLeft);
    const float along = isVertical() ? point.y - viewport.y : (rightToLeft ? viewport.getRight() - point.x : point.x - viewport.x);
    const float across = isVertical() ? (rightToLeft ? viewport.getRight() - insets.right - point.x : point.x - viewport.x - insets.left) : point.y - viewport.y - insets.top;
    return placement->findItemAt(getViewStart() + static_cast<double>(along), across);
}

// Accept picks the item pressed last up, and accept on another item drops the carried item there, or on the carried item puts it back. The carried item has no type, so it never drops outside the collection.
bool Collection::takeCarry(Context& context, const CollectionCell& cell) {
    DragSession& drag = context.getDrag();
    if (drag.isCarried() && drag.isFrom(getId())) {
        const std::string& carried = drag.getPayload().item;
        const std::optional<std::size_t> from = carried != cell.item ? findItem(carried) : std::nullopt;
        if (!from) {
            drag.cancel();
            return true;
        }

        context.emit(*this, Reordered{.item = carried, .from = *from + 1, .to = cell.index + 1});
        drag.takeDrop();
        return true;
    }

    if (drag.isActive() || lastPressed != cell.item) {
        return false;
    }

    drag.carry(*this, {.source = getId(), .item = cell.item});
    context.emit(*this, DragStarted{.item = cell.item, .index = cell.index + 1});
    return true;
}

std::optional<std::size_t> Collection::findCellIndex(std::string_view item) const {
    const auto found = std::ranges::find(cells, item, [](const std::shared_ptr<CollectionCell>& cell) -> std::string_view { return cell->item; });
    return found != cells.end() ? std::optional<std::size_t>((*found)->index) : std::nullopt;
}

// The lifted item follows the pointer above the other cells, along the axis of a list and freely in a grid, while the others open the place where it would land, or a mark shows it where the items take different lanes.
bool Collection::drawLifted(Context& context, ItemStack::Id reveal) {
    CollectionCell* cell = findCell(lift->index);
    if (cell == nullptr || cell->waiting) {
        return false;
    }

    if (opening && !opensPlaces()) {
        DrawList& marks = context.getFrameDrawList();
        Painter painter(marks);
        paintDropMark(painter, context, getItemRect(opening->to), opening->to < opening->from);
        context.play(marks);
    }

    const math::Vec2 offset = context.getDrag().findOffset(*this, lift->item).value_or(math::Vec2{});
    const math::Rect2D rect = getItemRect(lift->index).translated(offset);
    const bool focused = drawRaised(context, *cell, rect.translated(math::Vec2{} - cell->slide), reveal);

    DrawList& over = context.getFrameDrawList();
    Painter painter(over);
    Surfaces::outline(painter, rect, context.getColor(Theme::Color::Accent), context.getMetric(Theme::Metric::CellRadius), context.getMetric(Theme::Metric::FocusWidth));
    context.play(over);
    return focused;
}

bool Collection::drawSettling(Context& context, ItemStack::Id reveal) {
    const std::optional<std::size_t> index = findCellIndex(settling);
    CollectionCell* cell = index ? findCell(*index) : nullptr;
    const bool drawn = cell != nullptr && !cell->waiting && *index != findSticky();
    if (!drawn || cell->slide == getOpenedOffset(*index)) {
        settling.clear();
        return drawn && drawCell(context, *cell, getItemRect(*index), reveal);
    }

    return drawRaised(context, *cell, getItemRect(*index), reveal);
}

// A cell over the others lies on the raised color, so none of them shows through it.
bool Collection::drawRaised(Context& context, CollectionCell& cell, const math::Rect2D& rect, ItemStack::Id reveal) {
    DrawList& under = context.getFrameDrawList();
    Painter painter(under);
    Surfaces::fill(painter, rect.translated(cell.slide), context.getColor(Theme::Color::Raised), context.getMetric(Theme::Metric::CellRadius));
    context.play(under);
    return drawCell(context, cell, rect, reveal);
}

// The mark is a bar in the gap on the side of the target the item lands on: across the axis of a list and of the lane of a staggered grid, and along it between the lanes of a grid.
void Collection::paintDropMark(Painter& painter, Context& context, const math::Rect2D& target, bool before) const {
    const float width = context.getMetric(Theme::Metric::FocusWidth);
    const float half = gapLength * 0.5F + width * 0.5F;
    const math::Color color = context.getColor(Theme::Color::Accent);
    const bool acrossAxis = arrangement != Arrangement::Grid;
    if (acrossAxis == isVertical()) {
        const float y = before ? target.y - half : target.getBottom() + half - width;
        Surfaces::fill(painter, {target.x, y, target.width, width}, color, width * 0.5F);
        return;
    }

    const bool startSide = before != rightToLeft;
    const float x = startSide ? target.x - half : target.getRight() + half - width;
    Surfaces::fill(painter, {x, target.y, width, target.height}, color, width * 0.5F);
}

// The carried item shows an outline, and the focused item a mark on the side the carried item would land on.
void Collection::paintCarryMarks(Painter& painter, Context& context, const CollectionCell& cell, const math::Rect2D& rect, ItemStack::Id item) const {
    const std::string& carried = context.getDrag().getPayload().item;
    if (carried == cell.item) {
        Surfaces::outline(painter, rect, context.getColor(Theme::Color::Accent), context.getMetric(Theme::Metric::CellRadius), context.getMetric(Theme::Metric::FocusWidth));
        return;
    }

    if (context.getFocus().getFocusedTarget() != item) {
        return;
    }

    if (const std::optional<std::size_t> from = findCellIndex(carried)) {
        paintDropMark(painter, context, rect, cell.index < *from);
    }
}

// A pull past the refresh distance at the start of a refreshable list asks the app to refresh it. The motion of the frame ran before the finger let go, so the content flings through this frame here and never stands still as the finger lifts.
void Collection::finishDrag(Context& context) {
    const bool pulled = pullToRefresh->getPull() > 0.0;
    ScrollArbiter& arbiter = context.getBackend().getScrollArbiter();
    const bool reached = pullToRefresh->release() && arbiter.getPress().lifted;
    const ScrollArbiter::Fling release = arbiter.takeRelease(context.getId(this), scroller->getPhysics());
    scroller->release(pulled ? 0.0 : toOffset(release.velocity), release.late);
    landRelease();
    ScrollFinger::passFlings(arbiter, *scroller, scrollId, isMirrored(), context.getDeltaSeconds());
    scroller->update(context.getDeltaSeconds());
    dragging = false;

    if (pullsToRefresh() && !refreshing && reached) {
        refreshing = true;
        context.emit(*this, Refreshed{});
    }
}

// Paging moves the focus to the first item of the next or previous view, or to the first or last item, and a wrap along the axis jumps to the other end.
void Collection::takePaging(Context& context) {
    const std::optional<FocusNavigator::Paging> paging = context.getFocus().takePaging();
    if (!paging) {
        return;
    }

    using Kind = FocusNavigator::Paging::Kind;
    const std::size_t last = getCount() - 1;
    std::size_t target = 0;
    ScrollAlign align = ScrollAlign::Start;
    if (paging->kind == Kind::Previous || paging->kind == Kind::Next) {
        const bool forward = paging->kind == Kind::Next;
        const double offset = scroller->getOffset();
        const double start = std::clamp(offset + (forward ? getMainLength() : -getMainLength()), 0.0, scroller->getMaximum());
        target = std::fabs(start - offset) < kSettleDistance ? (forward ? last : 0) : findFirstFrom(start);
    } else if (paging->kind == Kind::Last) {
        target = last;
        align = ScrollAlign::End;
    } else if (paging->kind == Kind::Wrap) {
        const bool forward = isVertical() ? paging->direction == FocusDirection::Down : (paging->direction == FocusDirection::Right) != rightToLeft;
        target = forward ? 0 : last;
        align = forward ? ScrollAlign::Start : ScrollAlign::End;
    }

    pendingFocus = target;
    requestScroll(target, {.align = align, .offset = 0.0F, .animated = true});
}

void Collection::requestScroll(std::size_t index, ScrollRequest request) {
    pendingScroll = PendingScroll{.index = index, .request = request, .distance = std::nullopt, .focused = false, .target = -1.0, .stableFrames = 0};
}

void Collection::followFocus(std::size_t index) {
    requestScroll(index, {.align = focusAlign, .offset = 0.0F, .animated = true});
    pendingScroll->focused = true;
}

// The length at the start of the view that the sticky item before an item covers while the view shows the item.
double Collection::getStickyLength(std::size_t index) const {
    const auto after = std::ranges::upper_bound(stickyItems, index);
    if (after == stickyItems.begin() || *(after - 1) == index) {
        return 0.0;
    }

    return placement->getExtent(*(after - 1));
}

double Collection::findScrollTarget(const PendingScroll& pending) const {
    const double start = getItemStart(pending.index);
    if (pending.distance) {
        return start - *pending.distance;
    }

    const double length = placement->getExtent(pending.index);
    const double view = getMainLength();
    const bool clearsFade = pending.focused && pending.request.align == ScrollAlign::Nearest;
    const double fade = std::max(0.0, static_cast<double>(fadeLength) - std::min(getPaddingStart(), static_cast<double>(getPaddingEnd())));
    const double inset = clearsFade ? std::clamp((view - getStickyLength(pending.index) - length) * 0.5, 0.0, fade) : static_cast<double>(pending.request.offset);
    const double toStart = start - getPaddingStart() - inset - getStickyLength(pending.index);
    const double toEnd = start + length - view + getPaddingEnd() + inset;
    switch (pending.request.align) {
    case ScrollAlign::Start:
        return toStart;
    case ScrollAlign::End:
        return toEnd;
    case ScrollAlign::Center:
        return start + (length - view) * 0.5 - inset;
    case ScrollAlign::Nearest:
        break;
    }

    // An item longer than the view shows its start, since no place shows it whole.
    const double offset = scroller->getOffset();
    if (offset > toStart || toEnd > toStart) {
        return toStart;
    }

    return offset < toEnd ? toEnd : offset;
}

// A scroll to an item aims again every frame, since items measured on the way move it, and ends once the item is measured and its place held still for a few frames.
void Collection::resolveScroll() {
    if (!pendingScroll) {
        return;
    }

    PendingScroll& pending = *pendingScroll;
    if (pending.index >= getCount()) {
        pendingScroll.reset();
        return;
    }

    const double target = std::clamp(findScrollTarget(pending), 0.0, scroller->getMaximum());
    const bool steady = std::fabs(target - pending.target) < kSettleDistance && sizes->isMeasured(pending.index);
    const bool arrived = std::fabs(scroller->getOffset() - target) < kSettleDistance;
    pending.stableFrames = steady ? pending.stableFrames + 1 : 0;
    pending.target = target;

    // A smooth scroll to a far item jumps to a view away from it first, so it neither takes long nor binds every item on the way.
    const double far = getMainLength() * 2.0;
    if (pending.request.animated && std::fabs(target - scroller->getOffset()) > far) {
        scroller->jumpTo(target + (target > scroller->getOffset() ? -getMainLength() : getMainLength()));
    }

    if (!pending.request.animated) {
        scroller->jumpTo(target);
    } else if (!arrived || !scroller->isResting()) {
        scroller->animateTo(target);
    }

    if (pending.stableFrames >= kStableFrames && arrived && scroller->isResting()) {
        pendingScroll.reset();
    }
}

// Once the player lets go and the content rests, it springs to the nearest place its snapping names.
void Collection::settle() {
    if (snap == ScrollSnap::None || pendingScroll || dragging || !scroller->isResting() || idle < kSnapDelay) {
        return;
    }

    const double point = std::clamp(findSnapPoint(scroller->getOffset()), 0.0, scroller->getMaximum());
    if (std::fabs(point - scroller->getOffset()) > kSettleDistance) {
        scroller->animateTo(point);
    }
}

// A release that goes on past an end stays as it is, so the content stretches there or hands its speed to the area around it.
void Collection::landRelease() {
    if (!scroller->takeRelease() || snap == ScrollSnap::None || pendingScroll || getCount() == 0) {
        return;
    }

    const double landing = scroller->getLanding();
    const double point = std::clamp(findLanding(), 0.0, scroller->getMaximum());
    const bool outside = landing < 0.0 || landing > scroller->getMaximum();
    if (!outside || std::fabs(point - scroller->getOffset()) > kSettleDistance) {
        scroller->land(point);
    }
}

// Pages turn one at a time, and a flick turns one however short it is. Items glide as far as the speed of the finger takes them, and a flick reaches at least the next one.
double Collection::findLanding() const {
    const int flick = scroller->getFlick();
    if (snap == ScrollSnap::Page) {
        return flick != 0 ? findNextSnapPoint(flick) : findSnapPoint(scroller->getOffset());
    }

    const double nearest = findSnapPoint(scroller->getLanding());
    const bool turned = (nearest - scroller->getOffset()) * flick > kSettleDistance;
    return flick == 0 || turned ? nearest : findNextSnapPoint(flick);
}

double Collection::findNextSnapPoint(int direction) const {
    const double offset = scroller->getOffset();
    const double view = getMainLength();
    const bool forward = direction > 0;
    if (snap == ScrollSnap::Center) {
        const double centered = findSnapPoint(offset);
        if ((centered - offset) * direction > kSettleDistance) {
            return centered;
        }

        const double middle = getViewStart() + view * 0.5;
        const double start = placement->findPlace(middle).start;
        const double beside = forward ? placement->findNextStart(middle).value_or(start) : start - 1.0;
        return findCentered(beside);
    }

    // The gap of a refresh is a place of its own at the start.
    const double moved = offset - refreshGap;
    if (refreshGap > 0.0 && (forward ? moved < -kSettleDistance : moved <= kSettleDistance)) {
        return forward ? refreshGap : 0.0;
    }

    const double from = moved + (forward ? kSettleDistance : -kSettleDistance);
    if (snap == ScrollSnap::Page) {
        return refreshGap + (view > 0.0 ? (forward ? std::floor(from / view) + 1.0 : std::ceil(from / view) - 1.0) * view : moved);
    }

    return refreshGap + (forward ? placement->findNextStart(from).value_or(scroller->getMaximum()) : placement->findPlace(from).start);
}

// The gap of a refresh is a place of its own at the start, and the snap places follow it.
double Collection::findSnapPoint(double offset) const {
    const double view = getMainLength();
    if (snap == ScrollSnap::Center) {
        return findCentered(offset + (getViewStart() - scroller->getOffset()) + view * 0.5);
    }

    if (offset < refreshGap * 0.5) {
        return 0.0;
    }

    const double moved = std::max(0.0, offset - refreshGap);
    if (snap == ScrollSnap::Page) {
        return refreshGap + (view > 0.0 ? std::round(moved / view) * view : moved);
    }

    const double before = placement->findPlace(moved).start;
    const std::optional<double> after = placement->findNextStart(moved);
    return refreshGap + (!after || moved - before <= *after - moved ? before : *after);
}

double Collection::findCentered(double along) const {
    const CollectionPlacement::Place place = placement->findPlace(along);
    return getPaddingStart() + place.start + (place.length - getMainLength()) * 0.5;
}

// Cells draw in item order inside the clip of the view, and the current sticky item draws last at the start of the view, pushed out by the next one.
void Collection::drawCells(Context& context, const Range& window, std::optional<std::size_t> sticky, CellEdges& edges) {
    Backend& backend = context.getBackend();
    const ItemStack::Id reveal = context.getFocus().getReveal();
    if (edges.after) {
        context.pushClip(*edges.after);
    }

    bool focusDrawn = false;
    for (const std::shared_ptr<CollectionCell>& cell : cells) {
        if (cell->index >= window.first && cell->index <= window.last && cell->index != sticky && !cell->waiting && (!lift || cell->index != lift->index) && (settling.empty() || cell->item != settling)) {
            edges.fade(backend, cell->type.isSticky() ? edges.headers : edges.items);
            focusDrawn = drawCell(context, *cell, getItemRect(cell->index), reveal) || focusDrawn;
        }
    }

    edges.fade(backend, edges.items);
    drawLeaving(context);
    if (edges.after) {
        context.popClip();
    }

    if (edges.pinned) {
        edges.fade(backend, edges.headers);
        focusDrawn = drawCell(context, *findCell(*sticky), *edges.pinned, reveal) || focusDrawn;
    }

    // The item that waits for the focus takes it wherever it lies, and the next direction brings it into view.
    if (pendingFocus && (*pendingFocus < window.first || *pendingFocus > window.last) && *pendingFocus != sticky && (!lift || *pendingFocus != lift->index)) {
        if (CollectionCell* cell = findCell(*pendingFocus); cell != nullptr && !cell->waiting) {
            focusDrawn = drawCell(context, *cell, getItemRect(cell->index), reveal) || focusDrawn;
        }
    }

    if (lift) {
        focusDrawn = drawLifted(context, reveal) || focusDrawn;
    } else if (!settling.empty()) {
        focusDrawn = drawSettling(context, reveal) || focusDrawn;
    }

    edges.fade(backend, std::nullopt);
    drawProxy(context, focusDrawn, reveal);
    passFocusOn(context, window);
    if (pendingFocus) {
        context.getFocus().awaitFocus();
    }
}

// An item without a target, such as a header or a disabled item, passes the focus that waits for it on to the nearest item in view that has one, the item after it before the one as far before it. An item of a page that still loads keeps the focus waiting.
void Collection::passFocusOn(Context& context, const Range& window) {
    if (!pendingFocus || pendingScroll) {
        return;
    }

    const std::size_t waited = *pendingFocus;
    const CollectionCell* pending = findCell(waited);
    if (pending == nullptr || pending->waiting || pending->focusable || pending->item.empty()) {
        return;
    }

    std::optional<std::size_t> nearest;
    std::size_t shortest = 0;
    for (const std::shared_ptr<CollectionCell>& cell : cells) {
        if (cell->index < window.first || cell->index > window.last || cell->waiting || !cell->focusable) {
            continue;
        }

        const bool after = cell->index > waited;
        const std::size_t distance = after ? cell->index - waited : waited - cell->index;
        if (!nearest || distance < shortest || (distance == shortest && after)) {
            nearest = cell->index;
            shortest = distance;
        }
    }

    if (nearest) {
        pendingFocus = nearest;
        context.requestFrame();
    }
}

// The sticky item stays at the start of the view until the next sticky item reaches it and pushes it out.
std::optional<math::Rect2D> Collection::placeSticky(std::size_t index) const {
    const CollectionCell* cell = findCell(index);
    if (cell == nullptr || cell->waiting) {
        return std::nullopt;
    }

    math::Rect2D rect = getItemRect(index);
    const float length = isVertical() ? rect.height : rect.width;
    float pinned = 0.0F;
    if (const auto next = std::ranges::upper_bound(stickyItems, index); next != stickyItems.end()) {
        const math::Rect2D following = getItemRect(*next);
        const float horizontalRoom = rightToLeft ? viewport.getRight() - following.getRight() : following.x - viewport.x;
        const float room = isVertical() ? following.y - viewport.y : horizontalRoom;
        pinned = std::min(0.0F, room - length);
    }

    if (isVertical()) {
        rect.y = viewport.y + pinned;
    } else {
        rect.x = rightToLeft ? viewport.getRight() - length - pinned : viewport.x + pinned;
    }

    return rect;
}

math::Rect2D Collection::cutSticky(const math::Rect2D& area, const math::Rect2D& pinned) const {
    if (isVertical()) {
        const float top = std::clamp(pinned.getBottom(), area.y, area.getBottom());
        return {area.x, top, area.width, area.getBottom() - top};
    }

    const float left = rightToLeft ? area.x : std::clamp(pinned.getRight(), area.x, area.getRight());
    const float right = rightToLeft ? std::clamp(pinned.x, area.x, area.getRight()) : area.getRight();
    return {left, area.y, right - left, area.height};
}

double Collection::getPassedLength(std::size_t index, const math::Rect2D& pinned) const {
    const math::Rect2D natural = getItemRect(index);
    if (isVertical()) {
        return pinned.y - natural.y;
    }

    return rightToLeft ? natural.getRight() - pinned.getRight() : pinned.x - natural.x;
}

// A cell draws between the id of its item, so the state of its controls follows the item, with its events turned into events of the collection. An interactive cell is one focus target that paints its state behind its parts. Returns whether the cell holds the focus.
bool Collection::drawCell(Context& context, CollectionCell& cell, const math::Rect2D& layoutRect, ItemStack::Id reveal) {
    FocusNavigator& focus = context.getFocus();
    const math::Rect2D rect = snapCorner(layoutRect.translated(cell.slide));
    const std::size_t index = cell.index;
    if (cell.item.empty()) {
        context.pushId(static_cast<int>(index));
    } else {
        context.pushId(cell.item);
    }

    const std::size_t firstTarget = focus.getTargetCount();
    bool clicked = false;
    cellClicks = 1;
    context.nameItem(cell.item, rect);
    {
        const Context::EventRedirect redirect(context, *this, cell);
        focus.enterCell(*this, cell.item);

        // An interactive cell is one element for screen readers, which reads the texts of its parts as its label and reaches the target of the cell.
        const bool interactive = cell.type.isInteractive() && !cell.item.empty();
        AccessibilityTree& accessibility = context.getAccessibility();
        if (interactive) {
            clicked = drawInteractive(context, cell, rect);
            const bool chosen = selection != Selection::None && selected[index] != 0;
            const auto states = static_cast<std::uint8_t>((chosen ? platform::AccessibilityElement::Selected : 0) | describeCellAccessibility(cell));
            const ItemStack::Id target = context.getId(kCellTarget);
            accessibility.beginMerged(context, target, rect, platform::AccessibilityElement::Role::Button, states);
        } else {
            accessibility.beginGroup(context, context.getId("##item"), rect, platform::AccessibilityElement::Role::Group, {});
        }

        accessibility.placeItem(index + 1);

        const std::string_view outer = accessibility.beginGroupLabel(getCellLabel(context, cell.item));
        drawFaded(context, cell, rect);
        accessibility.endGroupLabel(outer);
        if (interactive) {
            accessibility.endMerged(context.getText(cell.root->getCommon().accessibilityLabel));
        } else {
            accessibility.endGroup();
        }

        focus.leaveCell();
    }

    context.popId();

    // The item a press starts on is the one a drag lifts, which the press of a control inside its cell does not hide.
    const PointerFrame& pointer = context.getBackend().getPointer();
    const std::optional<math::Vec2> place = pointer.getPosition();
    const bool pressedHere = pointer.hasBegun() && getPointerState().isOver() && place && rect.contains(*place) && viewport.contains(*place);
    if (reorderable && !lift && pressedHere) {
        pressCandidate = cell.item;
    }

    if (clicked) {
        press(context, index);
    }

    if (reveal != 0 && focus.hasTargetSince(firstTarget, reveal)) {
        followFocus(index);
    }

    if (pendingScroll && pendingScroll->index == index) {
        focus.markShownSince(firstTarget);
    }

    cell.focusable = focus.getTargetCount() > firstTarget;
    if (pendingFocus == index && focus.focusFirstSince(firstTarget)) {
        pendingFocus.reset();
    }

    const std::optional<ItemStack::Id> focused = focus.findFocusedSince(firstTarget);
    if (!focused) {
        return false;
    }

    focusedTarget = *focused;
    rememberedTarget = *focused;

    if (focusedIndex != index || focusedItem != cell.item) {
        focusedIndex = index;
        focusedItem = cell.item;
        context.emit(*this, ItemFocused{.item = cell.item, .index = index + 1});

        if (selectionFollowsFocus && selection == Selection::Single && selected[index] == 0) {
            press(context, index);
        }
    }

    return true;
}

// The cell paints the surface of its state and what its kind paints behind its parts, and returns whether it was clicked, which a press that picks up or drops a carried item or that its kind takes is not.
bool Collection::drawInteractive(Context& context, CollectionCell& cell, const math::Rect2D& rect) {
    const float radius = context.getMetric(Theme::Metric::CellRadius);
    const Widgets::Interaction state = Widgets::interact(context, rect, radius, kCellTarget);
    const ItemStack::Id item = state.id;
    cellClicks = std::max(1, state.clicks);
    const bool chosen = selection != Selection::None && selected[cell.index] != 0;

    // The surface of the cell follows the pointer, the selection and the carried item every frame, while the cell paints its parts over it.
    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    if (context.getSurface(Theme::Surface::Cell) != nullptr) {
        Surfaces::draw(painter, context, Theme::Surface::Cell, rect, context.getColor(Theme::Color::Raised), std::nullopt, radius);
    }

    ListRow::paintHighlight(painter, context, rect, state.state, chosen, context.getInnerRadii(rect, radius));
    paintCell(painter, context, cell, rect);

    const bool activated = context.getFocus().isActivated(item);
    const bool carried = state.clicked && reorderable && activated && takeCarry(context, cell);
    const std::optional<math::Vec2> point = activated ? std::nullopt : context.getBackend().getPointer().getPosition();
    const bool clicked = state.clicked && !carried && !takePress(context, cell.index, rect, point);
    const DragSession& drag = context.getDrag();
    if (reorderable && drag.isCarried() && drag.isFrom(getId())) {
        paintCarryMarks(painter, context, cell, rect, item);
    }

    context.play(list);
    return clicked;
}

void Collection::press(Context& context, std::size_t index, std::optional<std::string_view> column) {
    lastPressed = source->getId(index);
    Selected event{.item = std::string(source->getId(index)), .index = index + 1, .clicks = cellClicks, .selected = std::nullopt, .column = column ? std::optional<std::string>(*column) : std::nullopt};
    if (selection == Selection::Single) {
        for (std::size_t other = 0; other < selected.size(); ++other) {
            select(other, other == index);
        }

        event.selected = true;
    } else if (selection == Selection::Multiple) {
        select(index, selected[index] == 0);
        event.selected = selected[index] != 0;
    }

    context.playSound(Theme::Sound::Press);
    context.emit(*this, event);
}

void Collection::select(std::size_t index, bool value) {
    if ((selected[index] != 0) == value) {
        return;
    }

    selected[index] = value ? 1 : 0;

    if (CollectionCell* cell = findCell(index)) {
        cell->type.bindSelection(*cell, value);
    }
}

// The focused item whose cell does not draw keeps a target at its place, so the focus stays on it until the player asks to see it again. Focus that went elsewhere leaves the collection.
void Collection::drawProxy(Context& context, bool focusDrawn, ItemStack::Id reveal) {
    if (focusDrawn) {
        return;
    }

    if (focusedTarget == 0 || context.getFocus().getFocusedTarget() != focusedTarget || !focusedIndex || *focusedIndex >= getCount() || source->getId(*focusedIndex) != focusedItem) {
        focusedTarget = 0;
        focusedIndex.reset();
        focusedItem.clear();
        return;
    }

    FocusNavigator& focus = context.getFocus();
    focus.enterCell(*this, focusedItem);
    focus.addProxyTarget(focusedTarget, getItemRect(*focusedIndex));
    focus.leaveCell();

    if (reveal == focusedTarget) {
        followFocus(*focusedIndex);
    }
}

// Every cell arranges at the corner of the view and draws moved to its rectangle of the screen, as the content of a scroll does, so a cell that only moves keeps its layout and its paint. It draws through a reshape that fades it while its opacity is below one, the way a node fades with its transform.
void Collection::drawFaded(Context& context, CollectionCell& cell, const math::Rect2D& rect) {
    cell.placed = rect;
    const math::Vec2 around = context.getTranslation();
    LayoutContext cellLayout(context);
    const math::Vec2 corner{cellLayout.roundX(viewport.x - around.x), cellLayout.roundY(viewport.y - around.y)};
    cell.root->cellHolder = this;
    cell.root->arrange(cellLayout, {corner.x, corner.y, rect.width, rect.height});
    prepareCell(context, cell);

    const bool fading = cell.opacity < 1.0F;
    if (fading) {
        Transform faded;
        faded.opacity = cell.opacity;
        context.pushReshape(faded, rect.getCenter());
    }

    context.pushTranslation(rect.getMin() - around - corner);
    cell.root->draw(context);
    context.popTranslation();
    if (fading) {
        context.popReshape();
    }
}

// The cells of removed items draw where they were while they fade out, disabled, so they take neither input nor the focus.
void Collection::drawLeaving(Context& context) {
    for (const std::shared_ptr<CollectionCell>& cell : leavingCells) {
        if (cell->item.empty()) {
            context.pushId(cell.get());
        } else {
            context.pushId(cell->item);
        }

        const Context::EventRedirect redirect(context, *this, *cell);
        context.beginDisabled(true);
        drawFaded(context, *cell, cell->placed);
        context.endDisabled();
        context.popId();
    }
}

void Collection::drawEmpty(Context& context) {
    auto placeholders = getLayoutChildren();
    if (!placeholders.empty()) {
        placeholders.front()->draw(context);
    }
}

// The ring stands in the middle of the gap over the first row and scrolls away with it. It closes with the pull, and a closed ring tells that letting go refreshes.
void Collection::drawRefresh(Context& context) {
    const PullToRefresh::Ring ring = pullToRefresh->getRing();
    if (ring.presence <= 0.0F) {
        return;
    }

    const float radius = context.getMetric(Theme::Metric::ControlHeight) * kRefreshRadius;
    const auto middle = static_cast<float>(refreshGap * 0.5 - scroller->getOffset());
    const math::Vec2 center{viewport.getCenter().x, viewport.y + middle};
    const math::Color accent = context.getColor(Theme::Color::Accent);
    const math::Color color = accent.withAlpha(accent.a * ring.presence);
    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    if (ring.turning) {
        Widgets::paintSpinner(painter, context, center, radius, color);
    } else {
        Widgets::paintRing(painter, center, radius, ring.closed, color);
    }

    context.play(list);
}

std::pair<std::size_t, std::size_t> Collection::findShown() const {
    const double start = getViewStart();
    const CollectionPlacement::Range shown = placement->findRange(start, start + getMainLength() - kSettleDistance);
    return {shown.first, shown.last};
}

// The words change with the items that show, so a list that rests writes nothing.
void Collection::describeItems(Context& context) {
    AccessibilityTree& accessibility = context.getAccessibility();
    if (!accessibility.isEnabled()) {
        return;
    }

    const std::pair<std::size_t, std::size_t> shown = findShown();
    if (shown != describedItems || getCount() != describedCount) {
        describedItems = shown;
        describedCount = getCount();
        itemsText.arguments = core::Variant::fromMap({{"first", core::Variant::fromInteger(static_cast<std::int64_t>(shown.first) + 1)}, {"last", core::Variant::fromInteger(static_cast<std::int64_t>(shown.second) + 1)}, {"count", core::Variant::fromInteger(static_cast<std::int64_t>(describedCount))}});
        itemsText.translation.revision = 0;
    }

    accessibility.countItems(describedCount, context.getText(itemsText));
}

// The visible range, the ends of the items and the end of a scroll are reported when they change, at most once per frame.
void Collection::report(Context& context) {
    const std::size_t count = getCount();
    std::optional<std::pair<std::size_t, std::size_t>> range;
    if (count > 0) {
        range = findShown();
    }

    if (range && range != visibleRange) {
        context.emit(*this, VisibleChanged{.first = range->first + 1, .last = range->second + 1});
    }

    visibleRange = range;

    if (range && range->second + static_cast<std::size_t>(endThreshold) + 1 >= count && endReported != count) {
        endReported = count;
        context.emit(*this, EndReached{.count = count});
    }

    if (range && range->first <= static_cast<std::size_t>(endThreshold) && startReported != count) {
        startReported = count;
        context.emit(*this, StartReached{.count = count});
    }

    for (const LoadFailed& failure : std::exchange(failures, {})) {
        context.emit(*this, failure);
    }

    // The first frame only learns where the content lies.
    const double offset = getScrollOffset();
    const bool scrolling = dragging || !scroller->isResting();
    if (scrolling && !moving && isListening(Notice::ScrollStart)) {
        context.emit(*this, ScrollStarted{.offset = static_cast<float>(reportedOffset.value_or(offset))});
    }

    if (reportedOffset && *reportedOffset != offset && isListening(Notice::OffsetChange)) {
        context.emit(*this, OffsetChanged{.offset = static_cast<float>(offset), .maxOffset = static_cast<float>(std::max(0.0, scroller->getMaximum() - refreshGap))});
    }

    reportedOffset = offset;
    if (moving && !scrolling && range) {
        const std::size_t first = std::min(findFirstFrom(getViewStart()), count - 1);
        context.emit(*this, ScrollEnded{.offset = static_cast<float>(offset), .item = std::string(source->getId(first))});
    }

    moving = scrolling;
}

// Cells that drew in the last frame and not in this one, such as released cells, hear that they stopped drawing, with their events turned into events of the collection.
void Collection::noticeHiddenCells(Context& context) {
    noticeReleasedCells(context);

    for (const std::shared_ptr<CollectionCell>& cell : cells) {
        if (cell->root->drawnFrame + 1 == context.getFrame()) {
            const Context::EventRedirect redirect(context, *this, *cell);
            cell->root->noticeStoppedDrawing(context);
        }
    }
}

// Changes that arrive while the collection does not draw apply at once once it shows again, so no item fades in for them.
void Collection::drawingStopped(Context& context) {
    lift.reset();
    opening.reset();
    settling.clear();

    for (const std::shared_ptr<CollectionCell>& cell : leavingCells) {
        recycle(cell);
    }

    leavingCells.clear();
    entering.clear();
    drawing = false;
    noticeReleasedCells(context);

    for (const std::shared_ptr<CollectionCell>& cell : cells) {
        const Context::EventRedirect redirect(context, *this, *cell);
        cell->root->noticeStoppedDrawing(context);
    }
}

// The cells that wait in the pools for their next item keep their nodes, so they hear it too.
void Collection::mountEnded(Context& context) {
    // clang-format off
    const auto endMount = [&](CollectionCell& cell) {
        const Context::EventRedirect redirect(context, *this, cell);
        cell.root->endMount(context);
    };
    // clang-format on

    for (const std::shared_ptr<CollectionCell>& cell : cells) {
        endMount(*cell);
    }

    if (types) {
        types->forEachPooled(endMount);
    }
}

void Collection::noticeReleasedCells(Context& context) {
    for (const std::shared_ptr<CollectionCell>& cell : released) {
        const Context::EventRedirect redirect(context, *this, *cell);
        cell->root->noticeStoppedDrawing(context);
    }

    released.clear();
}

const NodeEvent::Cell& Collection::describeCell(CollectionCell& cell, const Component& component, bool notice) {
    if (!notice && cell.index != CollectionCell::kNoIndex) {
        cell.type.writeBack(cell, component, *source);
    }

    eventCell.part.assign(component.getId());
    eventCell.item.assign(cell.item);
    eventCell.index = cell.index == CollectionCell::kNoIndex ? std::nullopt : std::optional<std::size_t>(cell.index + 1);
    eventCell.type.assign(cell.getType());
    return eventCell;
}

const NodeEvent::Cell* Collection::nameCell(const Component& root, const Component& part) {
    const auto found = std::ranges::find(cells, &root, [](const std::shared_ptr<CollectionCell>& cell) { return cell->root.get(); });
    return found != cells.end() ? &describeCell(**found, part, false) : nullptr;
}

bool Collection::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::ScrollArea;
    if (refreshable && refreshing) {
        element.states |= platform::AccessibilityElement::Busy;
    }

    return true;
}

void Collection::command(Context& context, std::string_view name, const core::Json& arguments) {
    if (name != "focus") {
        Component::command(context, name, arguments);
        return;
    }

    if (!arguments.is_null() && !(arguments.is_object() && arguments.empty())) {
        throw std::invalid_argument("The \"focus\" command takes no arguments.");
    }

    if (getCount() > 0) {
        focusItem(std::min(focusedIndex.value_or(visibleRange ? visibleRange->first : 0), getCount() - 1));
    } else {
        requestFocus(context);
    }
}

void Collection::setBinder(std::string_view type, Binder binder) {
    const std::optional<std::uint16_t> found = types->find(type);
    if (!found) {
        throw std::invalid_argument("The collection \"" + getId() + "\" has no type named \"" + std::string(type) + "\".");
    }

    binders[*found] = std::move(binder);

    for (const std::shared_ptr<CollectionCell>& cell : cells) {
        cell->stale = cell->stale || &cell->type == &types->get(*found);
    }
}

// The items of pages that did not load have no id yet, so an empty id names no item.
std::optional<std::size_t> Collection::findItem(std::string_view itemId) const {
    if (itemId.empty()) {
        return std::nullopt;
    }

    for (std::size_t index = 0; source && index < source->getCount(); ++index) {
        if (source->getId(index) == itemId) {
            return index;
        }
    }

    return std::nullopt;
}

void Collection::scrollTo(std::size_t index, const ScrollRequest& request) {
    checkFinite(request.offset, "offset of a scroll to an item");
    hold.reset();
    requestScroll(index, request);
}

void Collection::checkFinite(double value, std::string_view what) const {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The " + std::string(what) + " of the collection \"" + getId() + "\" must be a finite number.");
    }
}

// An offset the app asks for applies to the items as they are now, so the lines of a change it made meanwhile arrange first, and the view no longer holds what it showed.
void Collection::refreshRange() {
    hold.reset();

    if (renderedFrame > 0) {
        ensureArranged();
        scroller->setRange(getScrollMaximum(), getMainLength());
    }
}

void Collection::scrollBy(double distance, bool animated) {
    checkFinite(distance, "distance to scroll");
    refreshRange();
    pendingScroll.reset();

    const double from = scroller->isAnimating() ? scroller->getTarget() : scroller->getOffset();
    const double target = std::clamp(from + distance, 0.0, scroller->getMaximum());
    if (animated) {
        scroller->animateTo(target);
    } else {
        scroller->jumpTo(target);
    }
}

double Collection::getScrollOffset() const noexcept {
    return refreshGap > 0.0 ? std::max(0.0, scroller->getOffset() - refreshGap) : scroller->getOffset();
}

void Collection::setScrollOffset(double value) {
    checkFinite(value, "scroll offset");
    refreshRange();
    pendingScroll.reset();
    scroller->jumpTo(value > 0.0 ? value + refreshGap : value);
}

void Collection::focusItem(std::size_t index) {
    pendingFocus = index;
    followFocus(index);
}

std::vector<std::size_t> Collection::getSelected() const {
    std::vector<std::size_t> indices;
    for (std::size_t index = 0; index < selected.size(); ++index) {
        if (selected[index] != 0) {
            indices.push_back(index);
        }
    }

    return indices;
}

// The range that showed may hold items that a change removed before the next draw, and then no item keeps the place.
Collection::State Collection::save() const {
    State saved;
    if (visibleRange && source && visibleRange->first < source->getCount()) {
        const std::size_t first = visibleRange->first;
        saved.item = source->getId(first);
        saved.distance = static_cast<float>(getItemStart(first) - scroller->getOffset());
    }

    saved.focused = focusedItem;
    return saved;
}

// The saved item goes back to its saved distance from the start of the view and the saved focus returns, for the items that still exist.
void Collection::restore(const State& value) {
    checkFinite(value.distance, "distance of a saved state");
    if (const std::optional<std::size_t> index = findItem(value.item)) {
        const ScrollRequest request{.align = ScrollAlign::Start, .offset = 0.0F, .animated = false};
        pendingScroll = PendingScroll{.index = *index, .request = request, .distance = value.distance, .target = -1.0, .stableFrames = 0};
    }

    if (const std::optional<std::size_t> focused = value.focused.empty() ? std::nullopt : findItem(value.focused)) {
        pendingFocus = focused;
    }
}

CollectionCell* Collection::findCell(std::size_t index) const noexcept {
    const auto found = std::ranges::lower_bound(cells, index, {}, [](const std::shared_ptr<CollectionCell>& cell) { return cell->index; });
    return found != cells.end() && (*found)->index == index ? found->get() : nullptr;
}

} // namespace haylen::ui
