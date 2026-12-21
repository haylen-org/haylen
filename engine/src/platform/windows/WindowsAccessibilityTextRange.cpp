#include "platform/windows/WindowsAccessibilityTextRange.hpp"

#include <oleauto.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <numeric>
#include <string>
#include <string_view>

#include "core/WideText.hpp"
#include "haylen/math/Rect2D.hpp"
#include "platform/AccessibilityText.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/windows/WindowsAccessibilityElement.hpp"
#include "platform/windows/WindowsAccessibilityTree.hpp"

namespace haylen::platform {

WindowsAccessibilityTextRange::WindowsAccessibilityTextRange(std::weak_ptr<WindowsAccessibilityTree> owner, std::uint64_t element, Span characters) noexcept : tree(std::move(owner)), id(element), span(characters) {}

Microsoft::WRL::ComPtr<WindowsAccessibilityTextRange> WindowsAccessibilityTextRange::create(std::weak_ptr<WindowsAccessibilityTree> owner, std::uint64_t element, std::uint32_t first, std::uint32_t last) {
    Microsoft::WRL::ComPtr<WindowsAccessibilityTextRange> range;
    range.Attach(new WindowsAccessibilityTextRange(std::move(owner), element, {.first = first, .last = last}));
    return range;
}

// The array holds its own reference of the range, which the client releases with the array.
HRESULT WindowsAccessibilityTextRange::returnArray(ITextRangeProvider* range, SAFEARRAY** array) {
    *array = nullptr;
    SAFEARRAY* ranges = SafeArrayCreateVector(VT_UNKNOWN, 0, range != nullptr ? 1U : 0U);
    if (ranges == nullptr) {
        return E_OUTOFMEMORY;
    }

    if (range != nullptr) {
        LONG index = 0;
        const HRESULT stored = SafeArrayPutElement(ranges, &index, static_cast<IUnknown*>(range));
        if (FAILED(stored)) {
            SafeArrayDestroy(ranges);
            return stored;
        }
    }

    *array = ranges;
    return S_OK;
}

IFACEMETHODIMP WindowsAccessibilityTextRange::QueryInterface(REFIID interfaceId, void** object) {
    if (interfaceId == __uuidof(IUnknown) || interfaceId == __uuidof(ITextRangeProvider)) {
        *object = static_cast<ITextRangeProvider*>(this);
    } else if (interfaceId == kInterface) {
        *object = this;
    } else {
        *object = nullptr;
        return E_NOINTERFACE;
    }

    AddRef();
    return S_OK;
}

IFACEMETHODIMP_(ULONG) WindowsAccessibilityTextRange::AddRef() {
    return ++references;
}

IFACEMETHODIMP_(ULONG) WindowsAccessibilityTextRange::Release() {
    const ULONG left = --references;
    if (left == 0) {
        delete this;
    }

    return left;
}

IFACEMETHODIMP WindowsAccessibilityTextRange::Clone(ITextRangeProvider** copy) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return clone(copy); });
}

IFACEMETHODIMP WindowsAccessibilityTextRange::Compare(ITextRangeProvider* range, BOOL* same) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return compare(range, same); });
}

IFACEMETHODIMP WindowsAccessibilityTextRange::CompareEndpoints(TextPatternRangeEndpoint endpoint, ITextRangeProvider* targetRange, TextPatternRangeEndpoint targetEndpoint, int* difference) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return compareEndpoints(endpoint, targetRange, targetEndpoint, difference); });
}

IFACEMETHODIMP WindowsAccessibilityTextRange::ExpandToEnclosingUnit(TextUnit unit) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return expand(unit); });
}

// The ranges of the engine carry no attributes of their text, so no range has one.
IFACEMETHODIMP WindowsAccessibilityTextRange::FindAttribute(TEXTATTRIBUTEID, VARIANT, BOOL, ITextRangeProvider** found) {
    *found = nullptr;
    return S_OK;
}

IFACEMETHODIMP WindowsAccessibilityTextRange::FindText(BSTR sought, BOOL backward, BOOL ignoreCase, ITextRangeProvider** found) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return findText(sought, backward != FALSE, ignoreCase != FALSE, found); });
}

// Every attribute of the text answers the value of UI Automation for an attribute that a provider does not support.
IFACEMETHODIMP WindowsAccessibilityTextRange::GetAttributeValue(TEXTATTRIBUTEID, VARIANT* value) {
    IUnknown* notSupported = nullptr;
    const HRESULT result = UiaGetReservedNotSupportedValue(&notSupported);
    value->vt = SUCCEEDED(result) ? VT_UNKNOWN : VT_EMPTY;
    value->punkVal = notSupported;
    return result;
}

IFACEMETHODIMP WindowsAccessibilityTextRange::GetBoundingRectangles(SAFEARRAY** rectangles) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return getBoundingRectangles(rectangles); });
}

IFACEMETHODIMP WindowsAccessibilityTextRange::GetEnclosingElement(IRawElementProviderSimple** enclosing) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return getEnclosingElement(enclosing); });
}

IFACEMETHODIMP WindowsAccessibilityTextRange::GetText(int maxLength, BSTR* text) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return getText(maxLength, text); });
}

IFACEMETHODIMP WindowsAccessibilityTextRange::Move(TextUnit unit, int count, int* moved) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return moveRange(unit, count, moved); });
}

IFACEMETHODIMP WindowsAccessibilityTextRange::MoveEndpointByUnit(TextPatternRangeEndpoint endpoint, TextUnit unit, int count, int* moved) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return moveEndpointByUnit(endpoint, unit, count, moved); });
}

IFACEMETHODIMP WindowsAccessibilityTextRange::MoveEndpointByRange(TextPatternRangeEndpoint endpoint, ITextRangeProvider* targetRange, TextPatternRangeEndpoint targetEndpoint) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return moveEndpointByRange(endpoint, targetRange, targetEndpoint); });
}

IFACEMETHODIMP WindowsAccessibilityTextRange::Select() {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return selectRange(); });
}

// A text of the engine has one selection, which a range replaces with `Select`.
IFACEMETHODIMP WindowsAccessibilityTextRange::AddToSelection() {
    return WindowsAccessibilityElement::kInvalidOperation;
}

IFACEMETHODIMP WindowsAccessibilityTextRange::RemoveFromSelection() {
    return WindowsAccessibilityElement::kInvalidOperation;
}

IFACEMETHODIMP WindowsAccessibilityTextRange::ScrollIntoView(BOOL) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return scrollIntoView(); });
}

// The text of an element of the engine holds no objects of its own.
IFACEMETHODIMP WindowsAccessibilityTextRange::GetChildren(SAFEARRAY** children) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return returnArray(nullptr, children); });
}

// The ranges of the engine answer an interface of their own, which every other range lacks.
Microsoft::WRL::ComPtr<WindowsAccessibilityTextRange> WindowsAccessibilityTextRange::fromProvider(ITextRangeProvider* provider) {
    Microsoft::WRL::ComPtr<WindowsAccessibilityTextRange> range;
    void* found = nullptr;
    if (provider != nullptr && SUCCEEDED(provider->QueryInterface(kInterface, &found))) {
        range.Attach(static_cast<WindowsAccessibilityTextRange*>(found));
    }

    return range;
}

// The places where the units of the text start, from the start of the text to its end, where a text without words or lines is one word or one line.
std::vector<std::uint32_t> WindowsAccessibilityTextRange::getBoundaries(const AccessibilityElement::TextRuns& runs, TextUnit unit) {
    const auto characters = static_cast<std::uint32_t>(runs.graphemes.size());
    std::vector<std::uint32_t> boundaries{0};
    switch (unit) {
    case TextUnit_Character:
        boundaries.resize(static_cast<std::size_t>(characters) + 1U);
        std::iota(boundaries.begin(), boundaries.end(), 0U);
        return boundaries;
    case TextUnit_Format:
    case TextUnit_Word:
        boundaries.insert(boundaries.end(), runs.wordStarts.begin(), runs.wordStarts.end());
        break;
    case TextUnit_Line:
    case TextUnit_Paragraph:
        boundaries.insert(boundaries.end(), runs.lineStarts.begin(), runs.lineStarts.end());
        break;
    case TextUnit_Page:
    case TextUnit_Document:
        break;
    }

    boundaries.push_back(characters);
    const auto repeated = std::ranges::unique(boundaries);
    boundaries.erase(repeated.begin(), repeated.end());
    return boundaries;
}

// The boundaries start at the start of the text, so a place always lies in a unit that starts at or before it.
std::uint32_t WindowsAccessibilityTextRange::getUnitStart(std::span<const std::uint32_t> boundaries, std::uint32_t place) noexcept {
    return *std::prev(std::ranges::upper_bound(boundaries, place));
}

std::uint32_t WindowsAccessibilityTextRange::getUnitEnd(std::span<const std::uint32_t> boundaries, std::uint32_t place) noexcept {
    const auto after = std::ranges::upper_bound(boundaries, place);
    return after != boundaries.end() ? *after : place;
}

// Moves a place to the boundary a count of units away, forward for a positive count and backward for a negative one, and answers the place it reached with the units it moved, which stop at the first and the last boundary. A place inside a unit moves backward first to the start of that unit.
std::pair<std::uint32_t, int> WindowsAccessibilityTextRange::step(std::span<const std::uint32_t> boundaries, std::uint32_t place, int count) noexcept {
    if (count > 0) {
        const auto next = std::ranges::upper_bound(boundaries, place);
        const std::ptrdiff_t taken = std::min<std::ptrdiff_t>(count, std::distance(next, boundaries.end()));
        return taken > 0 ? std::pair{*(next + taken - 1), static_cast<int>(taken)} : std::pair{place, 0};
    }

    const auto before = std::ranges::lower_bound(boundaries, place);
    const std::ptrdiff_t taken = std::min<std::ptrdiff_t>(-static_cast<std::ptrdiff_t>(count), std::distance(boundaries.begin(), before));
    return taken > 0 ? std::pair{*(before - taken), -static_cast<int>(taken)} : std::pair{place, 0};
}

std::uint32_t WindowsAccessibilityTextRange::getUnits(const Text& text, std::uint32_t character) noexcept {
    return character < text.units.size() ? text.units[character] : text.length;
}

// An endpoint that passes the other one takes it along, so the range becomes empty at the place.
void WindowsAccessibilityTextRange::placeEndpoint(Span& characters, TextPatternRangeEndpoint endpoint, std::uint32_t place) noexcept {
    if (endpoint == TextPatternRangeEndpoint_Start) {
        characters.first = place;
        characters.last = std::max(characters.last, place);
        return;
    }

    characters.last = place;
    characters.first = std::min(characters.first, place);
}

std::optional<WindowsAccessibilityTextRange::Text> WindowsAccessibilityTextRange::readText() const {
    const std::shared_ptr<WindowsAccessibilityTree> owner = tree.lock();
    std::optional<AccessibilityElement> element = owner != nullptr ? owner->find(id) : std::nullopt;
    if (!element) {
        return std::nullopt;
    }

    std::vector<std::uint32_t> starts = AccessibilityText::getStarts(*element, AccessibilityText::Unit::Utf16);
    const std::uint32_t units = AccessibilityText::getLength(*element, AccessibilityText::Unit::Utf16);
    return Text{.element = std::move(*element), .units = std::move(starts), .length = units};
}

// The value of an element may lose characters after a client made a range of it, so the range keeps within the characters that the value has now.
WindowsAccessibilityTextRange::Span WindowsAccessibilityTextRange::getSpan(const Text& text) const {
    const auto characters = static_cast<std::uint32_t>(text.element.text.graphemes.size());
    const std::scoped_lock lock(mutex);
    return {.first = std::min(span.first, characters), .last = std::min(span.last, characters)};
}

void WindowsAccessibilityTextRange::setSpan(Span characters) {
    const std::scoped_lock lock(mutex);
    span = characters;
}

HRESULT WindowsAccessibilityTextRange::clone(ITextRangeProvider** copy) const {
    *copy = nullptr;
    const std::optional<Text> content = readText();
    if (!content) {
        return WindowsAccessibilityElement::kElementNotAvailable;
    }

    const Span characters = getSpan(*content);
    *copy = create(tree, id, characters.first, characters.last).Detach();
    return S_OK;
}

// Ranges of different elements are never the same.
HRESULT WindowsAccessibilityTextRange::compare(ITextRangeProvider* range, BOOL* same) const {
    *same = FALSE;
    const Microsoft::WRL::ComPtr<WindowsAccessibilityTextRange> other = fromProvider(range);
    if (!other) {
        return E_INVALIDARG;
    }

    const std::optional<Text> content = readText();
    if (!content) {
        return WindowsAccessibilityElement::kElementNotAvailable;
    }

    if (other->id != id) {
        return S_OK;
    }

    const Span ours = getSpan(*content);
    const Span theirs = other->getSpan(*content);
    *same = ours.first == theirs.first && ours.last == theirs.last ? TRUE : FALSE;
    return S_OK;
}

// The difference counts characters, whose sign tells clients which endpoint comes first.
HRESULT WindowsAccessibilityTextRange::compareEndpoints(TextPatternRangeEndpoint endpoint, ITextRangeProvider* targetRange, TextPatternRangeEndpoint targetEndpoint, int* difference) const {
    *difference = 0;
    const Microsoft::WRL::ComPtr<WindowsAccessibilityTextRange> other = fromProvider(targetRange);
    if (!other || other->id != id) {
        return E_INVALIDARG;
    }

    const std::optional<Text> content = readText();
    if (!content) {
        return WindowsAccessibilityElement::kElementNotAvailable;
    }

    const Span ours = getSpan(*content);
    const Span theirs = other->getSpan(*content);
    const std::int64_t place = endpoint == TextPatternRangeEndpoint_Start ? ours.first : ours.last;
    const std::int64_t target = targetEndpoint == TextPatternRangeEndpoint_Start ? theirs.first : theirs.last;
    *difference = static_cast<int>(place - target);
    return S_OK;
}

// The range becomes the unit that holds its start, where the end of the text belongs to its last unit, as the caret at the end of a field stands on its last line.
HRESULT WindowsAccessibilityTextRange::expand(TextUnit unit) {
    const std::optional<Text> content = readText();
    if (!content) {
        return WindowsAccessibilityElement::kElementNotAvailable;
    }

    const auto characters = static_cast<std::uint32_t>(content->element.text.graphemes.size());
    const std::uint32_t from = getSpan(*content).first;
    const std::uint32_t place = from == characters && characters > 0 ? characters - 1 : from;
    const std::vector<std::uint32_t> boundaries = getBoundaries(content->element.text, unit);
    const std::uint32_t first = getUnitStart(boundaries, place);
    setSpan({.first = first, .last = getUnitEnd(boundaries, first)});
    return S_OK;
}

// The text matches in UTF-16 units of the range, and the range that it finds grows to the characters that hold the match.
HRESULT WindowsAccessibilityTextRange::findText(BSTR sought, bool backward, bool ignoreCase, ITextRangeProvider** found) const {
    *found = nullptr;
    const UINT size = sought != nullptr ? SysStringLen(sought) : 0U;
    if (size == 0) {
        return E_INVALIDARG;
    }

    const std::optional<Text> content = readText();
    if (!content) {
        return WindowsAccessibilityElement::kElementNotAvailable;
    }

    const Span characters = getSpan(*content);
    const std::uint32_t from = getUnits(*content, characters.first);
    const std::uint32_t to = getUnits(*content, characters.last);
    const std::wstring value = core::WideText::toWide(content->element.value);
    std::wstring searched(std::wstring_view(value).substr(from, to - from));
    std::wstring needle(sought, size);
    if (ignoreCase) {
        CharUpperBuffW(searched.data(), static_cast<DWORD>(searched.size()));
        CharUpperBuffW(needle.data(), static_cast<DWORD>(needle.size()));
    }

    const std::size_t position = backward ? searched.rfind(needle) : searched.find(needle);
    if (position == std::wstring::npos) {
        return S_OK;
    }

    const auto matchStart = static_cast<std::uint32_t>(from + position);
    const auto matchEnd = static_cast<std::uint32_t>(matchStart + needle.size());
    const std::uint32_t first = AccessibilityText::findCharacter(content->units, matchStart, content->length);
    const std::uint32_t last = AccessibilityText::findCharacter(content->units, matchEnd - 1, content->length) + 1;
    *found = create(tree, id, first, last).Detach();
    return S_OK;
}

// The engine knows where an element lies and not where each of its characters lies, so a range covers the part of its element that shows, and a range of an element that shows nothing has no rectangle.
HRESULT WindowsAccessibilityTextRange::getBoundingRectangles(SAFEARRAY** rectangles) const {
    *rectangles = nullptr;
    const std::shared_ptr<WindowsAccessibilityTree> owner = tree.lock();
    const std::optional<AccessibilityElement> element = owner != nullptr ? owner->find(id) : std::nullopt;
    if (!element) {
        return WindowsAccessibilityElement::kElementNotAvailable;
    }

    const math::Rect2D frame = owner->toScreen(element->bounds);
    const bool shows = frame.width > 0.0F && frame.height > 0.0F;
    const std::array<double, 4> sides{frame.x, frame.y, frame.width, frame.height};
    SAFEARRAY* array = SafeArrayCreateVector(VT_R8, 0, shows ? static_cast<ULONG>(sides.size()) : 0U);
    if (array == nullptr) {
        return E_OUTOFMEMORY;
    }

    for (LONG index = 0; shows && index < static_cast<LONG>(sides.size()); ++index) {
        double side = sides[static_cast<std::size_t>(index)];
        const HRESULT stored = SafeArrayPutElement(array, &index, &side);
        if (FAILED(stored)) {
            SafeArrayDestroy(array);
            return stored;
        }
    }

    *rectangles = array;
    return S_OK;
}

HRESULT WindowsAccessibilityTextRange::getEnclosingElement(IRawElementProviderSimple** enclosing) const {
    *enclosing = nullptr;
    const std::shared_ptr<WindowsAccessibilityTree> owner = tree.lock();
    if (owner == nullptr || !owner->find(id)) {
        return WindowsAccessibilityElement::kElementNotAvailable;
    }

    *enclosing = owner->getProvider(id).Detach();
    return S_OK;
}

// A length of -1 asks for the whole text of the range.
HRESULT WindowsAccessibilityTextRange::getText(int maxLength, BSTR* text) const {
    *text = nullptr;
    if (maxLength < -1) {
        return E_INVALIDARG;
    }

    const std::optional<Text> content = readText();
    if (!content) {
        return WindowsAccessibilityElement::kElementNotAvailable;
    }

    const Span characters = getSpan(*content);
    const std::uint32_t from = getUnits(*content, characters.first);
    const std::uint32_t to = getUnits(*content, characters.last);
    const std::wstring value = core::WideText::toWide(content->element.value);
    std::wstring_view part = std::wstring_view(value).substr(from, to - from);
    if (maxLength >= 0) {
        part = part.substr(0, static_cast<std::size_t>(maxLength));
    }

    *text = SysAllocStringLen(part.data(), static_cast<UINT>(part.size()));
    return *text != nullptr ? S_OK : E_OUTOFMEMORY;
}

// An empty range moves as a caret and stays empty. A range that spans text moves between the starts of the units before the end of the text and becomes the unit it reaches, so it keeps spanning a whole unit.
HRESULT WindowsAccessibilityTextRange::moveRange(TextUnit unit, int count, int* moved) {
    *moved = 0;
    const std::optional<Text> content = readText();
    if (!content) {
        return WindowsAccessibilityElement::kElementNotAvailable;
    }

    const Span characters = getSpan(*content);
    if (count == 0) {
        return S_OK;
    }

    const std::vector<std::uint32_t> boundaries = getBoundaries(content->element.text, unit);
    if (characters.first == characters.last) {
        const auto [place, steps] = step(boundaries, characters.first, count);
        setSpan({.first = place, .last = place});
        *moved = steps;
        return S_OK;
    }

    const std::span<const std::uint32_t> unitStarts(boundaries.data(), boundaries.size() - 1);
    const auto [place, steps] = step(unitStarts, getUnitStart(boundaries, characters.first), count);
    if (steps != 0) {
        setSpan({.first = place, .last = getUnitEnd(boundaries, place)});
    }

    *moved = steps;
    return S_OK;
}

HRESULT WindowsAccessibilityTextRange::moveEndpointByUnit(TextPatternRangeEndpoint endpoint, TextUnit unit, int count, int* moved) {
    *moved = 0;
    const std::optional<Text> content = readText();
    if (!content) {
        return WindowsAccessibilityElement::kElementNotAvailable;
    }

    Span characters = getSpan(*content);
    const std::vector<std::uint32_t> boundaries = getBoundaries(content->element.text, unit);
    const std::uint32_t from = endpoint == TextPatternRangeEndpoint_Start ? characters.first : characters.last;
    const auto [place, steps] = step(boundaries, from, count);
    placeEndpoint(characters, endpoint, place);
    setSpan(characters);
    *moved = steps;
    return S_OK;
}

HRESULT WindowsAccessibilityTextRange::moveEndpointByRange(TextPatternRangeEndpoint endpoint, ITextRangeProvider* targetRange, TextPatternRangeEndpoint targetEndpoint) {
    const Microsoft::WRL::ComPtr<WindowsAccessibilityTextRange> other = fromProvider(targetRange);
    if (!other || other->id != id) {
        return E_INVALIDARG;
    }

    const std::optional<Text> content = readText();
    if (!content) {
        return WindowsAccessibilityElement::kElementNotAvailable;
    }

    Span characters = getSpan(*content);
    const Span theirs = other->getSpan(*content);
    placeEndpoint(characters, endpoint, targetEndpoint == TextPatternRangeEndpoint_Start ? theirs.first : theirs.last);
    setSpan(characters);
    return S_OK;
}

// Selecting a range asks the UI to select its characters, which the element takes only while it takes a selection.
HRESULT WindowsAccessibilityTextRange::selectRange() const {
    const std::shared_ptr<WindowsAccessibilityTree> owner = tree.lock();
    const std::optional<Text> content = readText();
    if (owner == nullptr || !content) {
        return WindowsAccessibilityElement::kElementNotAvailable;
    }

    const Span characters = getSpan(*content);
    return owner->getProvider(id)->perform({.action = AccessibilityElement::SetSelection, .selectionStart = characters.first, .selectionEnd = characters.last});
}

// Every range lies in the frame of its element, so a range shows wherever its element shows.
HRESULT WindowsAccessibilityTextRange::scrollIntoView() const {
    const std::shared_ptr<WindowsAccessibilityTree> owner = tree.lock();
    return owner != nullptr && owner->find(id) ? S_OK : WindowsAccessibilityElement::kElementNotAvailable;
}

} // namespace haylen::platform
