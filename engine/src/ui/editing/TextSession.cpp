#include "ui/editing/TextSession.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"

namespace haylen::ui {

std::uint64_t TextSession::lastRevision = 0;

// A field still published when the UI ends, such as when the app restarts while it edits, stops editing with it.
TextSession::~TextSession() {
    if (published) {
        input.finish();
    }
}

void TextSession::receiveEdit(platform::TextInput::Edit edit) {
    if (active == 0 || edit.field != active) {
        return;
    }

    // Every change of the text stays an edit of its own, so the steps of undo are the same however many come within a frame. The platforms report the caret and the composition of a change apart from its text, so an edit with the same text completes the one before it.
    platform::TextInput::Edit* last = incoming.empty() ? nullptr : std::get_if<platform::TextInput::Edit>(&incoming.back());
    if (last != nullptr && last->revision == edit.revision && last->text == edit.text) {
        *last = std::move(edit);
        return;
    }

    incoming.emplace_back(std::move(edit));
}

void TextSession::receiveAction(platform::TextInput::Action value) {
    if (const std::optional<input::EditingKeys::Binding> wanted = input::EditingKeys::fromAction(value)) {
        incoming.emplace_back(*wanted);
        return;
    }

    actions.push_back(value);
}

// The field being edited takes the value with the caret after it, against the revision it has, so the value replaces its text as an edit of the native field would.
void TextSession::receiveAutofill(platform::TextInput::Edit edit) {
    if (edit.field == 0) {
        return;
    }

    if (edit.field == active) {
        const auto end = static_cast<int>(core::Utf8::countCodePoints(edit.text));
        incoming.emplace_back(platform::TextInput::Edit{.field = active, .revision = revision, .text = std::move(edit.text), .selectionStart = end, .selectionEnd = end});
        return;
    }

    const auto filled = std::ranges::find(autofills, edit.field, &platform::TextInput::Edit::field);
    if (filled != autofills.end()) {
        filled->text = std::move(edit.text);
        return;
    }

    autofills.push_back(std::move(edit));
}

bool TextSession::takeAutofill(ItemStack::Id id, std::string& value) {
    const auto filled = std::ranges::find(autofills, std::uint64_t{id}, &platform::TextInput::Edit::field);
    if (filled == autofills.end()) {
        return false;
    }

    value = std::move(filled->text);
    autofills.erase(filled);
    return true;
}

std::optional<std::pair<std::uint32_t, std::uint32_t>> TextSession::takeSelection(ItemStack::Id id) noexcept {
    if (!selectionRequest || selectionRequest->field != id) {
        return std::nullopt;
    }

    const SelectionRequest taken = *std::exchange(selectionRequest, std::nullopt);
    return std::pair{taken.start, taken.end};
}

std::optional<TextSession::Replacement> TextSession::takeReplacement(ItemStack::Id id) noexcept {
    if (!replacement || replacement->field != id) {
        return std::nullopt;
    }

    return std::exchange(replacement, std::nullopt);
}

void TextSession::beginFrame(const graphics::Viewport& frameViewport, float uiScale, float dragSlop, float deltaSeconds, bool pointerDown) {
    viewport = frameViewport;
    slop = dragSlop;
    origin = frameViewport.getVisibleRect().getMin();
    scale = uiScale;
    fields.clear();
    submittedForm = 0;
    activeThisFrame = false;

    // A keyboard that moved while the UI held its place under a press is already where it stops once the press lifts, so the UI glides there instead of jumping.
    if (pointerDown) {
        keyboardMoved = false;
        return;
    }

    // The field was drawn moved up by the lift of its GUI in the last frame, so its place without the lift decides how far the UI must move, and the field never leaves the top of the screen.
    float target = 0.0F;
    if (active != 0 && !keyboard.isEmpty()) {
        const float top = bounds.getTop() + fieldLift;
        const float overlap = bounds.getBottom() + fieldLift + kKeyboardMargin - keyboard.getTop();
        target = std::clamp(overlap, 0.0F, std::max(0.0F, top - kKeyboardMargin));
    }

    keyboardTarget = target;
    keyboardLift += (target - keyboardLift) * std::min(1.0F, deltaSeconds * kKeyboardSpeed);
    if (keyboardMoved || std::abs(target - keyboardLift) < 0.5F) {
        keyboardLift = target;
    }

    keyboardMoved = false;

    // The lift moves what the GUIs draw and never their layout, so the field moves by exactly the offset and its place without the offset stays the same whatever the offset is. It moves by whole pixels of the screen, so every edge stays on the pixel where the layout put it.
    keyboardOffset = LayoutContext::roundTo(keyboardLift, frameViewport.getPixelsPerUnit().y * uiScale);
}

void TextSession::addField(ItemStack::Id id, std::optional<Panes::Id> pane, const math::Rect2D& fieldBounds, float lift, const platform::TextInput::Options& fieldOptions, bool fieldTypesTabs) {
    fields.push_back({.id = id, .bounds = fieldBounds, .lift = lift, .options = fieldOptions, .form = currentForm, .typesTabs = fieldTypesTabs, .pane = pane});

    // The texts outlive the frame in the place of their field, so a field whose text did not grow reuses the storage of the frames before.
    if (fieldTexts.size() < fields.size()) {
        fieldTexts.emplace_back();
    }
}

void TextSession::placeHandles(ItemStack::Id id, const TextHandles::Field& field, const LoupeSource& source) {
    if (id != active) {
        return;
    }

    handles.place(field);
    loupeSource = &source;
}

void TextSession::setFieldText(ItemStack::Id id, std::string_view value) {
    const auto entry = std::ranges::find(fields, id, &Entry::id);
    if (entry == fields.end()) {
        return;
    }

    const auto index = static_cast<std::size_t>(entry - fields.begin());
    fieldTexts[index].assign(value);
}

void TextSession::submit(ItemStack::Id id) {
    const auto entry = std::ranges::find(fields, id, &Entry::id);
    if (entry == fields.end() || entry->form == 0) {
        return;
    }

    submittedForm = entry->form;
}

text::Editing::Result TextSession::synchronize(ItemStack::Id id, text::Editing& editing, bool changed, double time) {
    const auto entry = std::ranges::find(fields, id, &Entry::id);
    if (entry == fields.end()) {
        return {};
    }

    const bool activated = id != active;
    if (activated) {
        keepLeft();
        active = id;
        revision = ++lastRevision;
        pressed = false;
        incoming.clear();
        bases.clear();
        actions.clear();
        command.reset();
        pasted.reset();
        hideEditMenus();
        compositionStart = -1;
        compositionEnd = -1;
        caretRect = entry->bounds;
    }

    options = entry->options;
    form = entry->form;
    bounds = entry->bounds;
    fieldLift = entry->lift;
    fieldPane = entry->pane;
    typesTabs = entry->typesTabs;
    activeThisFrame = true;

    // A text that the UI, the app or the kind of the editor changed reaches the native field before the edits that came since are taken.
    const bool touched = std::exchange(pressed, false);
    if (activated) {
        keepText(editing, true);
    } else if (changed || touched || editing.getTextRevision() != textRevision) {
        advance(editing);
    }

    // The commands of an edit menu wait for the edits and the commands of the native field that came before them.
    text::Editing::Result result = takeEdits(editing, time);
    if (incoming.empty() && !activated) {
        const text::Editing::Result commanded = runCommand(editing, time);
        if (commanded.isChanged()) {
            advance(editing);
        }

        result.merge(commanded);
    }

    options.canUndo = editing.getHistory().canUndo();
    options.canRedo = editing.getHistory().canRedo();
    return result;
}

std::optional<input::EditingKeys::Binding> TextSession::takeNativeCommand(ItemStack::Id id) {
    const input::EditingKeys::Binding* wanted = id == active && !incoming.empty() ? std::get_if<input::EditingKeys::Binding>(&incoming.front()) : nullptr;
    if (wanted == nullptr) {
        return std::nullopt;
    }

    const input::EditingKeys::Binding taken = *wanted;
    incoming.erase(incoming.begin());
    return taken;
}

// The caret of a field that stops editing goes nowhere any more, so only what the person typed, took back and brought back counts.
text::Editing::Result TextSession::takeLastEdit(ItemStack::Id id, text::Editing& editing, bool changed, double time) {
    if (id != active) {
        return {};
    }

    if (changed || editing.getTextRevision() != textRevision) {
        advance(editing);
    }

    text::Editing::Result result = takeEdits(editing, time);
    while (const std::optional<input::EditingKeys::Binding> wanted = takeNativeCommand(id)) {
        const bool steps = wanted->command == text::Editing::Command::Undo || wanted->command == text::Editing::Command::Redo;
        if (steps) {
            const text::Editing::Result stepped = editing.run(wanted->command, false, {.time = time});
            if (stepped.isChanged()) {
                advance(editing);
            }

            result.merge(stepped);
        }

        result.merge(takeEdits(editing, time));
    }

    return result;
}

text::Editing::Result TextSession::takeEdits(text::Editing& editing, double time) {
    text::Editing::Result result;
    std::size_t taken = 0;
    for (; taken < incoming.size(); ++taken) {
        platform::TextInput::Edit* edit = std::get_if<platform::TextInput::Edit>(&incoming[taken]);
        if (edit == nullptr) {
            break;
        }

        result.merge(takeEdit(editing, std::move(*edit), time));
    }

    incoming.erase(incoming.begin(), incoming.begin() + static_cast<std::ptrdiff_t>(taken));
    return result;
}

// An edit made on a revision that the UI replaced meanwhile still reaches the text, while one on a revision of another field or too old to know answers nothing.
text::Editing::Result TextSession::takeEdit(text::Editing& editing, platform::TextInput::Edit edit, double time) {
    if (edit.revision == revision) {
        const bool composes = edit.compositionStart >= 0 && edit.compositionEnd > edit.compositionStart;
        if (composes) {
            editing.setComposing(true);
        }

        const auto start = static_cast<std::size_t>(std::max(0, edit.selectionStart));
        const auto end = static_cast<std::size_t>(std::max(0, edit.selectionEnd));
        text::Editing::Result result = editing.take(edit.text, start, end, window, time);
        if (!composes) {
            editing.setComposing(false);
        }

        compositionStart = edit.compositionStart;
        compositionEnd = edit.compositionEnd;
        const int typedIn = windowStart;
        keepText(editing, false);
        takeBack(edit.text);
        if (revision != edit.revision) {
            keepBase({.revision = edit.revision, .text = std::move(edit.text), .selectionStart = edit.selectionStart, .selectionEnd = edit.selectionEnd, .windowStart = typedIn});
        }

        return result;
    }

    const auto base = std::ranges::find(bases, edit.revision, &LateEdit::Base::revision);
    const bool repeated = base != bases.end() && base->text == edit.text && base->selectionStart == edit.selectionStart && base->selectionEnd == edit.selectionEnd;
    if (base == bases.end() || repeated) {
        return {};
    }

    text::Editing::Result result = LateEdit::apply(editing, *base, edit, time);
    base->text = std::move(edit.text);
    base->selectionStart = edit.selectionStart;
    base->selectionEnd = edit.selectionEnd;
    keepBase({.revision = revision, .text = text, .selectionStart = selectionStart, .selectionEnd = selectionEnd, .windowStart = windowStart});
    startRevision(editing);
    keepText(editing, true);
    return result;
}

void TextSession::advance(text::Editing& editing) {
    keepBase({.revision = revision, .text = text, .selectionStart = selectionStart, .selectionEnd = selectionEnd, .windowStart = windowStart});
    startRevision(editing);
    hideEditMenus();
    keepText(editing, true);
}

// The new text of the native field drops what the input method composed there.
void TextSession::startRevision(text::Editing& editing) {
    revision = ++lastRevision;
    compositionStart = -1;
    compositionEnd = -1;
    editing.setComposing(false);
}

void TextSession::keepBase(LateEdit::Base base) {
    if (bases.size() == kMaxBases) {
        bases.erase(bases.begin());
    }

    bases.push_back(std::move(base));
}

// The field refused a part of what the platform typed, such as the characters past its limit, so the text that it kept reaches the platform as a change of the UI once no composition runs.
void TextSession::takeBack(const std::string& typed) noexcept {
    const bool composing = compositionStart >= 0 && compositionEnd > compositionStart;
    if (!composing && typed != text) {
        revision = ++lastRevision;
    }
}

// The platform counts the selection in code points from the start of the window, from its start to its end whichever way the person selected. A window that the edits of the platform brought near the main range moves around it once no composition runs, with a revision of its own, so the platform takes the moved text whole.
void TextSession::keepText(const text::Editing& editing, bool placed) {
    using Unit = text::Document::Unit;
    const text::Document& document = editing.getDocument();
    const text::Selection::Range& range = editing.getSelection().getMain();
    const bool composing = compositionStart >= 0 && compositionEnd > compositionStart;
    if (placed) {
        window = text::EditingWindow::find(document, range.getFrom(), range.getTo());
    } else {
        window = text::EditingWindow(window.getBegin(), window.getEnd() + document.size() - windowedSize);
        if (!composing && isNearWindowEdge(document, range)) {
            window = text::EditingWindow::find(document, range.getFrom(), range.getTo());
            revision = ++lastRevision;
        }
    }

    windowedSize = document.size();
    textRevision = editing.getTextRevision();
    text.clear();
    document.appendText(window.getBegin(), window.getEnd(), text);

    const std::size_t start = document.convert(window.getBegin(), Unit::Byte, Unit::CodePoint);
    windowStart = static_cast<int>(start);
    selectionStart = static_cast<int>(document.convert(range.getFrom(), Unit::Byte, Unit::CodePoint) - start);
    selectionEnd = static_cast<int>(document.convert(range.getTo(), Unit::Byte, Unit::CodePoint) - start);
    selectionBackward = range.head < range.anchor;
    selectsAll = range.getFrom() == 0 && range.getTo() == document.size();
}

bool TextSession::isNearWindowEdge(const text::Document& document, const text::Selection::Range& range) const {
    using Unit = text::Document::Unit;
    const std::size_t from = document.convert(range.getFrom(), Unit::Byte, Unit::CodePoint);
    const std::size_t to = document.convert(range.getTo(), Unit::Byte, Unit::CodePoint);
    const std::size_t begin = document.convert(window.getBegin(), Unit::Byte, Unit::CodePoint);
    const std::size_t end = document.convert(window.getEnd(), Unit::Byte, Unit::CodePoint);
    const bool nearStart = window.getBegin() > 0 && from < begin + kWindowMargin;
    const bool nearEnd = window.getEnd() < document.size() && to + kWindowMargin > end;
    return nearStart || nearEnd;
}

void TextSession::receivePaste(std::uint64_t field, std::string value) {
    if (field != active) {
        return;
    }

    pasted = std::move(value);
}

// A secret field never hands its text to the clipboard, so its cut and copy do nothing, as its edit menu never offers them.
text::Editing::Result TextSession::runCommand(text::Editing& editing, double time) {
    text::Editing::Result result;
    if (pasted) {
        result = editing.run(text::Editing::Command::Paste, false, {.clipboard = *pasted, .time = time});
        pasted.reset();
    }

    if (command) {
        const platform::TextInput::EditCommand picked = *std::exchange(command, std::nullopt);
        result.merge(editing.run(toCommand(picked), false, {.time = time}));
    }

    return result;
}

text::Editing::Command TextSession::toCommand(platform::TextInput::EditCommand command) noexcept {
    switch (command) {
    case platform::TextInput::EditCommand::Cut:
        return text::Editing::Command::Cut;
    case platform::TextInput::EditCommand::Copy:
        return text::Editing::Command::Copy;
    case platform::TextInput::EditCommand::Paste:
        return text::Editing::Command::Paste;
    case platform::TextInput::EditCommand::SelectAll:
        return text::Editing::Command::SelectAll;
    }

    return text::Editing::Command::SelectAll;
}

// The return key of a field of many lines types a line, and the keys of a native field reach the UI as its actions.
bool TextSession::isLeftBy(const KeyEvent& event) const noexcept {
    if (active == 0 || !event.down || event.cancelled || (input.isNative() && !event.posted)) {
        return false;
    }

    switch (event.key) {
    case input::Key::Escape:
        return !event.repeat;
    case input::Key::Enter:
    case input::Key::KeypadEnter:
        return !event.repeat && options.keyboard != platform::TextInput::Keyboard::Multiline;
    case input::Key::Tab:
        return !event.modifiers.control && !event.modifiers.alt && (event.modifiers.shift || !typesTabs);
    default:
        return false;
    }
}

bool TextSession::isLeftBy(const TextEvent& event) const noexcept {
    using Action = platform::TextInput::Action;
    if (event.kind != TextEvent::Kind::Action || active == 0 || event.edit.field != active) {
        return false;
    }

    return event.action == Action::Submit || event.action == Action::Cancel || event.action == Action::Previous || (event.action == Action::Next && !typesTabs);
}

void TextSession::keepLeft() {
    if (active == 0) {
        return;
    }

    leftField = active;
    left = {.revision = revision, .text = text, .selectionStart = selectionStart, .selectionEnd = selectionEnd, .windowStart = windowStart};
}

std::u32string TextSession::takeLateTyping(const platform::TextInput::Edit& edit) {
    if (active == 0 || edit.field == active || edit.field != leftField || edit.revision != left.revision || edit.isComposing()) {
        return {};
    }

    std::u32string typed = LateEdit::findTyped(left, edit);
    left.text = edit.text;
    left.selectionStart = edit.selectionStart;
    left.selectionEnd = edit.selectionEnd;
    return typed;
}

bool TextSession::focusNextField() {
    if (active == 0 || following.first != active || following.second == 0) {
        return false;
    }

    focusTarget = following.second;
    return true;
}

// The fields of a form follow each other in the order they drew, and so do the fields outside every form.
void TextSession::noteFollowing() {
    following = {active, 0};
    const auto current = std::ranges::find(fields, active, &Entry::id);
    if (current == fields.end()) {
        return;
    }

    const auto next = std::find_if(current + 1, fields.end(), [this](const Entry& entry) { return entry.form == form; });
    if (next != fields.end()) {
        following.second = next->id;
    }
}

bool TextSession::takeFocus(ItemStack::Id id) noexcept {
    if (id == 0 || id != focusTarget) {
        return false;
    }

    focusTarget = 0;
    return true;
}

void TextSession::placeEditMenu(const math::Rect2D& selection) noexcept {
    if (menuRequest) {
        menuRequest->target = menuRequest->point ? math::Rect2D{menuRequest->point->x, menuRequest->point->y, 0.0F, 0.0F} : selection;
    }
}

// The menu offers what the field can do with its selection: cut and copy while it selects text that is no secret, paste always, and select all while some of the text is not selected. The menu of the system takes the field as the platform has it, so it shows once the field was published with its selection, and a system without a menu for the field leaves it to the UI.
void TextSession::showEditMenu() {
    const MenuRequest request = *std::exchange(menuRequest, std::nullopt);
    if (!request.target) {
        return;
    }

    std::vector<platform::TextInput::EditCommand> commands;
    const bool secret = options.keyboard == platform::TextInput::Keyboard::Password;
    if (!secret && selectionStart != selectionEnd) {
        commands.push_back(platform::TextInput::EditCommand::Cut);
        commands.push_back(platform::TextInput::EditCommand::Copy);
    }

    commands.push_back(platform::TextInput::EditCommand::Paste);
    if (!selectsAll) {
        commands.push_back(platform::TextInput::EditCommand::SelectAll);
    }

    if (!onWindow) {
        editMenu = EditMenu{.field = active, .target = *request.target, .atPoint = request.point.has_value(), .commands = std::move(commands)};
        return;
    }

    try {
        input.showEditMenu(active, toFramebuffer(*request.target), commands);
        systemMenuShown = true;
        editMenu.reset();
    } catch (const core::ContractError& error) {
        if (error.getResult() != HAYLEN_RESULT_UNSUPPORTED) {
            throw;
        }

        editMenu = EditMenu{.field = active, .target = *request.target, .atPoint = request.point.has_value(), .commands = std::move(commands)};
    }
}

void TextSession::hideEditMenus() {
    if (std::exchange(systemMenuShown, false)) {
        input.hideEditMenu();
    }

    closeEditMenu();
}

std::optional<platform::TextInput::Action> TextSession::takeAction(ItemStack::Id id) {
    if (id != active || actions.empty()) {
        return std::nullopt;
    }

    const platform::TextInput::Action action = actions.front();
    actions.erase(actions.begin());
    return action;
}

std::optional<std::pair<int, int>> TextSession::getComposition(ItemStack::Id id) const {
    if (id != active || compositionStart < 0 || compositionEnd <= compositionStart) {
        return std::nullopt;
    }

    return std::pair{windowStart + compositionStart, windowStart + compositionEnd};
}

// The field keeps the storage of the one published before it, so an edit that fits it costs no memory.
void TextSession::keepPublished(const math::Rect2D& fieldBounds, const math::Rect2D& caret) {
    if (!published) {
        published.emplace();
    }

    published->id = active;
    published->revision = revision;
    published->text = text;
    published->selectionStart = selectionStart;
    published->selectionEnd = selectionEnd;
    published->selectionBackward = selectionBackward;
    published->bounds = fieldBounds;
    published->caret = caret;
    published->options = options;
    published->form = form;
    published->windowStart = windowStart;
}

void TextSession::publish() {
    // Another editor that took the native input ends the editing of the field as a dismiss of the platform does, and the field never takes the input back as it lets the editing go.
    if (published && input.getEditedField() != published->id) {
        yielded = active;
        published.reset();
        actions.assign(1, platform::TextInput::Action::Dismissed);
    }

    // A system asks for the fields of a form as soon as one of them edits, so the platform hears of the fields on the screen first, while a field that stops editing leaves them only after its end.
    if (activeThisFrame && onWindow) {
        publishVisibleFields();
    }

    const bool composing = compositionStart >= 0 && compositionEnd > compositionStart;
    if (!activeThisFrame) {
        keepLeft();
        yielded = 0;
        active = 0;
        incoming.clear();
        bases.clear();
        actions.clear();
        command.reset();
        pasted.reset();
        menuRequest.reset();
        hideEditMenus();
        compositionStart = -1;
        compositionEnd = -1;

        // A field that a tap or the return key moves the editing to starts in the frame that the field before it stops, so the native input ends only once no field edits.
        if (published) {
            published.reset();
            input.finish();
        }
    } else if (active != yielded && !composing && !isOpenedByAHeldPress()) {
        // The field compares with the one the platform has in place, so a field that did not change costs no copy of its text.
        const math::Rect2D fieldBounds = onWindow ? toFramebuffer(bounds) : math::Rect2D{};
        const math::Rect2D caret = onWindow ? toFramebuffer(caretRect) : math::Rect2D{};
        const bool sameText = published && published->id == active && published->revision == revision && published->text == text && published->selectionStart == selectionStart && published->selectionEnd == selectionEnd && published->selectionBackward == selectionBackward && published->windowStart == windowStart;
        const bool same = sameText && published->bounds == fieldBounds && published->caret == caret && published->options == options && published->form == form;
        if (!same) {
            keepPublished(fieldBounds, caret);
            input.edit(*published);
        }

        if (menuRequest) {
            showEditMenu();
        }
    }

    noteFollowing();
    if (!activeThisFrame && onWindow) {
        publishVisibleFields();
    }

    if (submittedForm != 0) {
        input.submitForm(submittedForm);
    }

    // A value for a field that did not draw since the system filled it answers a field that is gone, as does a focus for a field that did not draw, and the handles go with a field that stopped editing or drawing.
    autofills.clear();
    focusTarget = 0;
    if (loupeSource == nullptr) {
        handles.hide();
    }

    loupeSource = nullptr;
}

// A field that the accept of a keyboard, a gamepad or a remote opens reaches the platform once the press ends, as native controls act on the release, so the release never types into the keyboard of the system, such as the key under the focus of the keyboard of the Apple TV.
bool TextSession::isOpenedByAHeldPress() const {
    const bool opening = !published || published->id != active;
    const bool keyHeld = keys.isDown(input::Key::Enter) || keys.isDown(input::Key::KeypadEnter) || keys.isDown(input::Key::Space);
    return opening && (keyHeld || keys.isDown(NavigationInput::Action::Accept));
}

math::Rect2D TextSession::toFramebuffer(const math::Rect2D& rect) const noexcept {
    return math::Rect2D::fromMinMax(viewport.toFramebuffer(rect.getMin() * scale + origin), viewport.toFramebuffer(rect.getMax() * scale + origin));
}

// The list is rebuilt every frame in storage kept from the frames before, with the text that each field holds, and the platform hears it only when it or the slop of a tap changes. A press that travels the slop of a drag scrolls instead of tapping.
void TextSession::publishVisibleFields() {
    visibleFields.resize(fields.size());
    for (std::size_t index = 0; index < fields.size(); ++index) {
        const Entry& entry = fields[index];
        platform::TextInput::Field& field = visibleFields[index];
        field.id = entry.id;
        field.text.assign(fieldTexts[index]);
        field.bounds = toFramebuffer(entry.bounds);
        field.options = entry.options;
        field.form = entry.form;
    }

    const float tapSlop = toFramebuffer({0.0F, 0.0F, slop, 0.0F}).width;
    if (visibleFields != sentFields || tapSlop != sentTapSlop) {
        input.setVisibleFields(visibleFields, tapSlop);
        sentFields = visibleFields;
        sentTapSlop = tapSlop;
    }
}

} // namespace haylen::ui
