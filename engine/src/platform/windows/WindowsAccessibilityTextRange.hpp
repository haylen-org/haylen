#pragma once

#include <windows.h>

#include <ole2.h>

#include <uiautomation.h>
#include <wrl/client.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "haylen/platform/AccessibilityElement.hpp"

namespace haylen::platform {

class WindowsAccessibilityTree;

// A range of the text of an element as the text pattern of UI Automation reads it, from one character of the value of the element to another, so a range always holds whole characters. Its places count the characters of the text runs of the element, and it answers clients in the UTF-16 units of Windows. Characters move by the characters of the runs, formats and words by their word starts, lines and paragraphs by their line starts, and pages and documents take the whole text. The engine knows where an element lies and not where each of its characters lies, so every range lies in the frame of its element. A range reads its element from the tree at every call, and a range whose element left the tree answers that the element is no longer available.
class WindowsAccessibilityTextRange final : public ITextRangeProvider {
  public:
    WindowsAccessibilityTextRange(const WindowsAccessibilityTextRange&) = delete;
    WindowsAccessibilityTextRange& operator=(const WindowsAccessibilityTextRange&) = delete;

    // A range of the characters of an element from `first` up to `last`.
    [[nodiscard]] static Microsoft::WRL::ComPtr<WindowsAccessibilityTextRange> create(std::weak_ptr<WindowsAccessibilityTree> owner, std::uint64_t element, std::uint32_t first, std::uint32_t last);

    // Answers an array of the range, or an empty array without one, as the text pattern answers its ranges.
    [[nodiscard]] static HRESULT returnArray(ITextRangeProvider* range, SAFEARRAY** array);

    IFACEMETHODIMP QueryInterface(REFIID interfaceId, void** object) override;
    IFACEMETHODIMP_(ULONG) AddRef() override;
    IFACEMETHODIMP_(ULONG) Release() override;

    IFACEMETHODIMP Clone(ITextRangeProvider** copy) override;
    IFACEMETHODIMP Compare(ITextRangeProvider* range, BOOL* same) override;
    IFACEMETHODIMP CompareEndpoints(TextPatternRangeEndpoint endpoint, ITextRangeProvider* targetRange, TextPatternRangeEndpoint targetEndpoint, int* difference) override;
    IFACEMETHODIMP ExpandToEnclosingUnit(TextUnit unit) override;
    IFACEMETHODIMP FindAttribute(TEXTATTRIBUTEID attribute, VARIANT value, BOOL backward, ITextRangeProvider** found) override;
    IFACEMETHODIMP FindText(BSTR sought, BOOL backward, BOOL ignoreCase, ITextRangeProvider** found) override;
    IFACEMETHODIMP GetAttributeValue(TEXTATTRIBUTEID attribute, VARIANT* value) override;
    IFACEMETHODIMP GetBoundingRectangles(SAFEARRAY** rectangles) override;
    IFACEMETHODIMP GetEnclosingElement(IRawElementProviderSimple** enclosing) override;
    IFACEMETHODIMP GetText(int maxLength, BSTR* text) override;
    IFACEMETHODIMP Move(TextUnit unit, int count, int* moved) override;
    IFACEMETHODIMP MoveEndpointByUnit(TextPatternRangeEndpoint endpoint, TextUnit unit, int count, int* moved) override;
    IFACEMETHODIMP MoveEndpointByRange(TextPatternRangeEndpoint endpoint, ITextRangeProvider* targetRange, TextPatternRangeEndpoint targetEndpoint) override;
    IFACEMETHODIMP Select() override;
    IFACEMETHODIMP AddToSelection() override;
    IFACEMETHODIMP RemoveFromSelection() override;
    IFACEMETHODIMP ScrollIntoView(BOOL alignToTop) override;
    IFACEMETHODIMP GetChildren(SAFEARRAY** children) override;

  private:
    // The characters that a range spans.
    struct Span {
        std::uint32_t first = 0;
        std::uint32_t last = 0;
    };

    // The element of a range with the start of each of its characters in UTF-16 units and the length of its value in those units.
    struct Text {
        AccessibilityElement element;
        std::vector<std::uint32_t> units;
        std::uint32_t length = 0;
    };

    // The interface that only the ranges of the engine answer, which finds the range of the engine behind a range that a client hands back.
    static constexpr GUID kInterface{0x70324E55, 0x483C, 0x4B64, {0x82, 0x46, 0x1F, 0xFF, 0x42, 0x4F, 0xB0, 0xE7}};

    WindowsAccessibilityTextRange(std::weak_ptr<WindowsAccessibilityTree> owner, std::uint64_t element, Span characters) noexcept;
    ~WindowsAccessibilityTextRange() = default;

    [[nodiscard]] static Microsoft::WRL::ComPtr<WindowsAccessibilityTextRange> fromProvider(ITextRangeProvider* provider);
    [[nodiscard]] static std::vector<std::uint32_t> getBoundaries(const AccessibilityElement::TextRuns& runs, TextUnit unit);
    [[nodiscard]] static std::uint32_t getUnitStart(std::span<const std::uint32_t> boundaries, std::uint32_t place) noexcept;
    [[nodiscard]] static std::uint32_t getUnitEnd(std::span<const std::uint32_t> boundaries, std::uint32_t place) noexcept;
    [[nodiscard]] static std::pair<std::uint32_t, int> step(std::span<const std::uint32_t> boundaries, std::uint32_t place, int count) noexcept;
    [[nodiscard]] static std::uint32_t getUnits(const Text& text, std::uint32_t character) noexcept;
    static void placeEndpoint(Span& characters, TextPatternRangeEndpoint endpoint, std::uint32_t place) noexcept;

    [[nodiscard]] std::optional<Text> readText() const;
    [[nodiscard]] Span getSpan(const Text& text) const;
    void setSpan(Span characters);
    [[nodiscard]] HRESULT clone(ITextRangeProvider** copy) const;
    [[nodiscard]] HRESULT compare(ITextRangeProvider* range, BOOL* same) const;
    [[nodiscard]] HRESULT compareEndpoints(TextPatternRangeEndpoint endpoint, ITextRangeProvider* targetRange, TextPatternRangeEndpoint targetEndpoint, int* difference) const;
    [[nodiscard]] HRESULT expand(TextUnit unit);
    [[nodiscard]] HRESULT findText(BSTR sought, bool backward, bool ignoreCase, ITextRangeProvider** found) const;
    [[nodiscard]] HRESULT getBoundingRectangles(SAFEARRAY** rectangles) const;
    [[nodiscard]] HRESULT getEnclosingElement(IRawElementProviderSimple** enclosing) const;
    [[nodiscard]] HRESULT getText(int maxLength, BSTR* text) const;
    [[nodiscard]] HRESULT moveRange(TextUnit unit, int count, int* moved);
    [[nodiscard]] HRESULT moveEndpointByUnit(TextPatternRangeEndpoint endpoint, TextUnit unit, int count, int* moved);
    [[nodiscard]] HRESULT moveEndpointByRange(TextPatternRangeEndpoint endpoint, ITextRangeProvider* targetRange, TextPatternRangeEndpoint targetEndpoint);
    [[nodiscard]] HRESULT selectRange() const;
    [[nodiscard]] HRESULT scrollIntoView() const;

    std::atomic<ULONG> references = 1;
    std::weak_ptr<WindowsAccessibilityTree> tree;
    std::uint64_t id;
    // UI Automation may call a range from several threads, so its span changes under a lock.
    mutable std::mutex mutex;
    Span span;
};

} // namespace haylen::platform
