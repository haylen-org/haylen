#include "haylen/ui/Backend.hpp"

#include <algorithm>
#include <array>
#include <bitset>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <functional>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <string>
#include <utility>

#include <imgui_internal.h>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/ui/NavigationInput.hpp"
#include "text/FontFile.hpp"
#include "ui/ImGuiFontLoader.hpp"
#include "ui/ScrollArbiter.hpp"
#include "ui/editing/TextSession.hpp"
#include "ui/input/PointerQueue.hpp"

namespace haylen::ui {

struct Backend::Recovery {
    ImGuiErrorRecoveryState state;
};

ImGuiKey Backend::toImGuiKey(input::Key key) noexcept {
    const auto code = static_cast<int>(key);
    if (key >= input::Key::A && key <= input::Key::Z) {
        return static_cast<ImGuiKey>(ImGuiKey_A + (code - static_cast<int>(input::Key::A)));
    }

    if (key >= input::Key::Digit0 && key <= input::Key::Digit9) {
        return static_cast<ImGuiKey>(ImGuiKey_0 + (code - static_cast<int>(input::Key::Digit0)));
    }

    if (key >= input::Key::F1 && key <= input::Key::F24) {
        return static_cast<ImGuiKey>(ImGuiKey_F1 + (code - static_cast<int>(input::Key::F1)));
    }

    if (key >= input::Key::Keypad0 && key <= input::Key::Keypad9) {
        return static_cast<ImGuiKey>(ImGuiKey_Keypad0 + (code - static_cast<int>(input::Key::Keypad0)));
    }

    switch (key) {
    case input::Key::Space:
        return ImGuiKey_Space;
    case input::Key::Apostrophe:
        return ImGuiKey_Apostrophe;
    case input::Key::Comma:
        return ImGuiKey_Comma;
    case input::Key::Minus:
        return ImGuiKey_Minus;
    case input::Key::Period:
        return ImGuiKey_Period;
    case input::Key::Slash:
        return ImGuiKey_Slash;
    case input::Key::Semicolon:
        return ImGuiKey_Semicolon;
    case input::Key::Equal:
        return ImGuiKey_Equal;
    case input::Key::LeftBracket:
        return ImGuiKey_LeftBracket;
    case input::Key::Backslash:
        return ImGuiKey_Backslash;
    case input::Key::RightBracket:
        return ImGuiKey_RightBracket;
    case input::Key::GraveAccent:
        return ImGuiKey_GraveAccent;
    case input::Key::Escape:
        return ImGuiKey_Escape;
    case input::Key::Enter:
        return ImGuiKey_Enter;
    case input::Key::Tab:
        return ImGuiKey_Tab;
    case input::Key::Backspace:
        return ImGuiKey_Backspace;
    case input::Key::Insert:
        return ImGuiKey_Insert;
    case input::Key::Delete:
        return ImGuiKey_Delete;
    case input::Key::Right:
        return ImGuiKey_RightArrow;
    case input::Key::Left:
        return ImGuiKey_LeftArrow;
    case input::Key::Down:
        return ImGuiKey_DownArrow;
    case input::Key::Up:
        return ImGuiKey_UpArrow;
    case input::Key::PageUp:
        return ImGuiKey_PageUp;
    case input::Key::PageDown:
        return ImGuiKey_PageDown;
    case input::Key::Home:
        return ImGuiKey_Home;
    case input::Key::End:
        return ImGuiKey_End;
    case input::Key::CapsLock:
        return ImGuiKey_CapsLock;
    case input::Key::ScrollLock:
        return ImGuiKey_ScrollLock;
    case input::Key::NumLock:
        return ImGuiKey_NumLock;
    case input::Key::PrintScreen:
        return ImGuiKey_PrintScreen;
    case input::Key::Pause:
        return ImGuiKey_Pause;
    case input::Key::KeypadDecimal:
        return ImGuiKey_KeypadDecimal;
    case input::Key::KeypadDivide:
        return ImGuiKey_KeypadDivide;
    case input::Key::KeypadMultiply:
        return ImGuiKey_KeypadMultiply;
    case input::Key::KeypadSubtract:
        return ImGuiKey_KeypadSubtract;
    case input::Key::KeypadAdd:
        return ImGuiKey_KeypadAdd;
    case input::Key::KeypadEnter:
        return ImGuiKey_KeypadEnter;
    case input::Key::KeypadEqual:
        return ImGuiKey_KeypadEqual;
    case input::Key::LeftShift:
        return ImGuiKey_LeftShift;
    case input::Key::LeftControl:
        return ImGuiKey_LeftCtrl;
    case input::Key::LeftAlt:
        return ImGuiKey_LeftAlt;
    case input::Key::LeftSuper:
        return ImGuiKey_LeftSuper;
    case input::Key::RightShift:
        return ImGuiKey_RightShift;
    case input::Key::RightControl:
        return ImGuiKey_RightCtrl;
    case input::Key::RightAlt:
        return ImGuiKey_RightAlt;
    case input::Key::RightSuper:
        return ImGuiKey_RightSuper;
    case input::Key::Menu:
        return ImGuiKey_Menu;
    default:
        return ImGuiKey_None;
    }
}

// The keys that edit or leave a focused text input, including the letters of shortcuts such as copy, paste and undo.
bool Backend::isEditKey(ImGuiKey key) noexcept {
    switch (key) {
    case ImGuiKey_Backspace:
    case ImGuiKey_Delete:
    case ImGuiKey_Insert:
    case ImGuiKey_Enter:
    case ImGuiKey_KeypadEnter:
    case ImGuiKey_Tab:
    case ImGuiKey_Escape:
    case ImGuiKey_LeftArrow:
    case ImGuiKey_RightArrow:
    case ImGuiKey_UpArrow:
    case ImGuiKey_DownArrow:
    case ImGuiKey_Home:
    case ImGuiKey_End:
    case ImGuiKey_PageUp:
    case ImGuiKey_PageDown:
        return true;
    default:
        return key >= ImGuiKey_A && key <= ImGuiKey_Z;
    }
}

platform::Window::Cursor Backend::toCursor(ImGuiMouseCursor value) noexcept {
    switch (value) {
    case ImGuiMouseCursor_TextInput:
        return platform::Window::Cursor::IBeam;
    case ImGuiMouseCursor_ResizeAll:
        return platform::Window::Cursor::ResizeAll;
    case ImGuiMouseCursor_ResizeNS:
        return platform::Window::Cursor::ResizeVertical;
    case ImGuiMouseCursor_ResizeEW:
        return platform::Window::Cursor::ResizeHorizontal;
    case ImGuiMouseCursor_ResizeNESW:
        return platform::Window::Cursor::ResizeDiagonalUp;
    case ImGuiMouseCursor_ResizeNWSE:
        return platform::Window::Cursor::ResizeDiagonalDown;
    case ImGuiMouseCursor_Hand:
        return platform::Window::Cursor::PointingHand;
    case ImGuiMouseCursor_NotAllowed:
        return platform::Window::Cursor::NotAllowed;
    default:
        return platform::Window::Cursor::Default;
    }
}

graphics::Image Backend::toImage(ImTextureData& texture) {
    const auto* pixels = static_cast<const std::uint8_t*>(texture.GetPixels());
    const auto count = static_cast<std::size_t>(texture.Width) * static_cast<std::size_t>(texture.Height);
    if (texture.Format == ImTextureFormat_RGBA32) {
        return {texture.Width, texture.Height, std::vector<std::uint8_t>(pixels, pixels + count * 4U)};
    }

    std::vector<std::uint8_t> expanded(count * 4U, 255);
    for (std::size_t index = 0; index < count; ++index) {
        expanded[index * 4U + 3U] = pixels[index];
    }

    return {texture.Width, texture.Height, std::move(expanded)};
}

math::Color Backend::toColor(ImU32 value) noexcept {
    return math::Color::fromRgba8(static_cast<std::uint8_t>(value & 0xFFU), static_cast<std::uint8_t>((value >> 8U) & 0xFFU), static_cast<std::uint8_t>((value >> 16U) & 0xFFU), static_cast<std::uint8_t>(value >> 24U));
}

Backend& Backend::getOwner(ImGuiContext* context) {
    return *static_cast<Backend*>(context->PlatformIO.Platform_ClipboardUserData);
}

const char* Backend::getClipboardText(ImGuiContext* context) {
    Backend& self = getOwner(context);
    self.clipboard = self.system.getClipboard();
    return self.clipboard.c_str();
}

void Backend::setClipboardText(ImGuiContext* context, const char* text) {
    getOwner(context).system.setClipboard(text, {});
}

math::Rect Backend::getClip(const ImDrawCmd& command) noexcept {
    return math::Rect::fromMinMax({command.ClipRect.x, command.ClipRect.y}, {command.ClipRect.z, command.ClipRect.w});
}

// Every mesh carries its own render state, so a request to reset it needs no work.
void Backend::resetRenderState(const ImDrawList*, const ImDrawCmd*) {}

// A box whose corners all round alike clips through the rounded clip of the renderer, and any other shape through a mask of the box.
void Backend::pushEffectClip(graphics2d::Renderer2D& renderer, const NodeEffect& effect) {
    if (effect.clip == Effects::Clip::Bounds) {
        renderer.pushClip(effect.bounds);
    } else if (isRoundClip(effect.shape)) {
        renderer.pushClip(effect.bounds, effect.shape.corners.front().radius.x);
    } else {
        renderer.pushMask({});
        renderer.drawBox(effect.bounds, effect.shape);
        renderer.endMaskShape();
    }
}

void Backend::popEffectClip(graphics2d::Renderer2D& renderer, const NodeEffect& effect) {
    if (effect.clip == Effects::Clip::Shape && !isRoundClip(effect.shape)) {
        renderer.popMask();
    } else {
        renderer.popClip();
    }
}

bool Backend::isRoundClip(const graphics2d::Box2D& shape) noexcept {
    const graphics2d::Box2D::Corner& first = shape.corners.front();
    // clang-format off
    return std::ranges::all_of(shape.corners, [&first](const graphics2d::Box2D::Corner& corner) {
        return corner.shape == graphics2d::Box2D::CornerShape::Round && corner.radius.x == first.radius.x && corner.radius.y == first.radius.x;
    });
    // clang-format on
}

Backend::Backend(graphics::Device& graphicsDevice, platform::Window& hostWindow, platform::System& hostSystem, std::span<const std::uint8_t> defaultFontData, std::span<const std::uint8_t> monospaceFontData) : device(graphicsDevice), window(hostWindow), system(hostSystem), recovery(std::make_unique<Recovery>()), textSession(std::make_unique<TextSession>(hostWindow.getTextInput())), scrollArbiter(std::make_unique<ScrollArbiter>()), pointerQueue(std::make_unique<PointerQueue>()) {
    imguiContext = ImGui::CreateContext();
    makeCurrent();

    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.BackendPlatformName = "haylen";
    io.BackendRendererName = "haylen-renderer2d";
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_HasMouseCursors | ImGuiBackendFlags_HasGamepad;
    io.Fonts->SetFontLoader(&ImGuiFontLoader::get());

    // The navigation actions reach ImGui as gamepad keys, so a remapped action moves the focus like its keys, and cancel never drops the focus.
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    io.ConfigNavEscapeClearFocusItem = false;

    // The window switcher of ImGui, which holding the west button of a gamepad or pressing Ctrl+Tab opens, is a tool of ImGui that apps never show.
    imguiContext->ConfigNavWindowingWithGamepad = false;
    imguiContext->ConfigNavWindowingKeyNext = 0;
    imguiContext->ConfigNavWindowingKeyPrev = 0;
    io.ConfigErrorRecoveryEnableTooltip = false;
    io.ConfigErrorRecoveryEnableDebugLog = false;

    // A held key repeats as the system repeats it, at the delay and the rate of its settings and once for each repeat whatever the frame rate, where the platform reports its repeats.
    io.ConfigKeyRepeatFromBackend = hostWindow.hasKeyRepeats();

    ImGuiPlatformIO& platform = ImGui::GetPlatformIO();
    platform.Platform_ClipboardUserData = this;
    platform.Platform_GetClipboardTextFn = &getClipboardText;
    platform.Platform_SetClipboardTextFn = &setClipboardText;
    platform.DrawCallback_ResetRenderState = &resetRenderState;
    platform.Renderer_TextureMaxWidth = graphicsDevice.getMaxTextureSize();
    platform.Renderer_TextureMaxHeight = graphicsDevice.getMaxTextureSize();

    ImGui::GetStyle().FontSizeBase = kBaseFontSize;
    ImGui::GetStyle().CircleTessellationMaxError = kCurveTolerance;
    addFont(std::string(kDefaultFontName), {.regular = {defaultFontData.begin(), defaultFontData.end()}});
    addFont(std::string(kMonospaceFontName), {.regular = {monospaceFontData.begin(), monospaceFontData.end()}});
}

Backend::~Backend() {
    ImGui::DestroyContext(imguiContext);
}

void Backend::makeCurrent() const {
    ImGui::SetCurrentContext(imguiContext);
}

TextSession& Backend::getTextSession() noexcept {
    return *textSession;
}

float Backend::getKeyboardOffset() const noexcept {
    return textSession->getKeyboardOffset();
}

float Backend::getKeyboardCover(const math::Rect& area) const noexcept {
    const math::Rect& keyboard = textSession->getKeyboardFrame();
    if (keyboard.isEmpty() || keyboard.getRight() <= area.x || keyboard.x >= area.getRight()) {
        return 0.0F;
    }

    return std::clamp(area.getBottom() - keyboard.getTop(), 0.0F, area.height);
}

std::optional<float> Backend::getKeyboardTop() const noexcept {
    const math::Rect& keyboard = textSession->getKeyboardFrame();
    if (keyboard.isEmpty()) {
        return std::nullopt;
    }

    return keyboard.getTop();
}

void Backend::noticeSafeArea(const graphics::Viewport& viewport) noexcept {
    safeRect = math::Rect::fromMinMax(toUi(viewport.getSafeRect().getMin()), toUi(viewport.getSafeRect().getMax()));
}

math::Rect Backend::getLiftedDisplayRect() const noexcept {
    return getDisplayRect().translated({0.0F, -getKeyboardOffset()});
}

math::Rect Backend::getLiftedSafeRect() const noexcept {
    return safeRect.translated({0.0F, -getKeyboardOffset()});
}

math::Rect Backend::getPopupArea() const noexcept {
    const math::Rect safe = getLiftedSafeRect();
    const float bottom = std::min(safe.getBottom(), getKeyboardTop().value_or(safe.getBottom()));
    const ImVec2 margin = imguiContext->Style.DisplaySafeAreaPadding;
    const math::Vec2 minimum{safe.x + margin.x, safe.y + margin.y};
    const math::Vec2 maximum{std::max(minimum.x, safe.getRight() - margin.x), std::max(minimum.y, bottom - margin.y)};
    return math::Rect::fromMinMax(minimum, maximum);
}

// ImGui only reads a font when it first draws with it, so broken data is caught here while the caller can still hear about it. The height divides the scale of the em square by the scale of the height, as ImGui sizes a face.
float Backend::readHeight(const std::string& name, std::span<const std::uint8_t> data) {
    const std::optional<text::FontFile> file = text::FontFile::read(data);
    if (!file) {
        throw std::runtime_error("The font \"" + name + "\" is not a TrueType or OpenType font.");
    }

    const text::FontFile::LineMetrics& lines = file->getLineMetrics();
    const float emScale = 1.0F / static_cast<float>(file->getUnitsPerEm());
    const float heightScale = 1.0F / static_cast<float>(lines.ascender - lines.descender);
    return emScale / heightScale;
}

ImFont* Backend::addFont(const std::string& name, FontFiles files) {
    makeCurrent();

    if (fonts.contains(name)) {
        throw std::invalid_argument("The UI already has a font named \"" + name + "\".");
    }

    checkFiles(name, files);

    // ImGui reads the font data for as long as the atlas lives, so the bytes stay owned here, and every face shares the fallbacks.
    std::vector<std::span<std::uint8_t>> fallbacks;
    for (std::vector<std::uint8_t>& fallback : files.fallbacks) {
        fallbacks.emplace_back(fontData.emplace_back(std::move(fallback)));
    }

    const std::size_t firstFile = fontData.size() - fallbacks.size();
    Typeface typeface{.regular = addFace(name, std::move(files.regular), fallbacks)};
    if (!files.bold.empty()) {
        typeface.bold = addFace(name, std::move(files.bold), fallbacks);
    }

    if (!files.italic.empty()) {
        typeface.italic = addFace(name, std::move(files.italic), fallbacks);
    }

    if (!files.boldItalic.empty()) {
        typeface.boldItalic = addFace(name, std::move(files.boldItalic), fallbacks);
    }

    for (std::size_t index = firstFile; index < fontData.size(); ++index) {
        typeface.files.push_back(fontData[index].data());
    }

    ImFont* regular = typeface.regular.font;
    fonts.emplace(name, std::move(typeface));
    return regular;
}

void Backend::checkFiles(const std::string& name, const FontFiles& files) {
    (void)readHeight(name, files.regular);

    for (const std::vector<std::uint8_t>* face : {&files.bold, &files.italic, &files.boldItalic}) {
        if (!face->empty()) {
            (void)readHeight(name, *face);
        }
    }

    for (const std::vector<std::uint8_t>& fallback : files.fallbacks) {
        (void)readHeight(name, fallback);
    }
}

// ImGui lets go of the data of a font it removed, so the bytes of the earlier files go with it.
void Backend::replaceFont(const std::string& name, FontFiles files) {
    makeCurrent();
    const auto found = fonts.find(name);
    if (found == fonts.end()) {
        throw std::invalid_argument("The UI has no font named \"" + name + "\".");
    }

    checkFiles(name, files);
    const Typeface earlier = std::move(found->second);
    fonts.erase(found);

    for (const Face& face : {earlier.regular, earlier.bold, earlier.italic, earlier.boldItalic}) {
        if (face.font != nullptr) {
            ImGui::GetIO().Fonts->RemoveFont(face.font);
        }
    }

    std::erase_if(fontData, [&earlier](const std::vector<std::uint8_t>& bytes) { return std::ranges::find(earlier.files, bytes.data()) != earlier.files.end(); });
    (void)addFont(name, std::move(files));
}

// ImGui draws each fallback at the size of the face it merges into, measured from ascent to descent, so a fallback scales by how much its em square differs from the em square of the face.
Backend::Face Backend::addFace(const std::string& name, std::vector<std::uint8_t> bytes, std::span<const std::span<std::uint8_t>> fallbacks) {
    std::vector<std::uint8_t>& data = fontData.emplace_back(std::move(bytes));
    const float height = readHeight(name, data);

    ImFontConfig config;
    config.FontDataOwnedByAtlas = false;
    ImFont* font = ImGui::GetIO().Fonts->AddFontFromMemoryTTF(data.data(), static_cast<int>(data.size()), kBaseFontSize, &config);

    for (const std::span<std::uint8_t> fallback : fallbacks) {
        ImFontConfig merged;
        merged.FontDataOwnedByAtlas = false;
        merged.MergeMode = true;
        merged.DstFont = font;
        merged.ExtraSizeScale = readHeight(name, fallback) / height;
        ImGui::GetIO().Fonts->AddFontFromMemoryTTF(fallback.data(), static_cast<int>(fallback.size()), kBaseFontSize, &merged);
    }

    return {.font = font, .height = height};
}

const Backend::Face& Backend::findFace(std::string_view name, bool bold, bool italic) const {
    const auto found = fonts.find(name);
    if (found == fonts.end()) {
        throw std::invalid_argument("The UI has no font named \"" + std::string(name) + "\".");
    }

    const Typeface& typeface = found->second;
    if (bold && italic && typeface.boldItalic.font != nullptr) {
        return typeface.boldItalic;
    }

    if (bold && typeface.bold.font != nullptr) {
        return typeface.bold;
    }

    if (italic && typeface.italic.font != nullptr) {
        return typeface.italic;
    }

    return typeface.regular;
}

ImFont* Backend::getFont(std::string_view name, bool bold, bool italic) const {
    return findFace(name, bold, italic).font;
}

float Backend::getFontHeight(std::string_view name, float size, bool bold, bool italic) const {
    return size * findFace(name, bold, italic).height;
}

// A native field edits the focused text itself, so its editing keys reach ImGui only as the actions the platform reports.
void Backend::handleKey(const KeyEvent& event) {
    makeCurrent();
    ImGuiIO& io = ImGui::GetIO();
    io.AddKeyEvent(ImGuiMod_Ctrl, event.modifiers.control);
    io.AddKeyEvent(ImGuiMod_Shift, event.modifiers.shift);
    io.AddKeyEvent(ImGuiMod_Alt, event.modifiers.alt);
    io.AddKeyEvent(ImGuiMod_Super, event.modifiers.super);

    const ImGuiKey key = toImGuiKey(event.key);
    const bool native = event.down && textSession->isNativeEditing() && isEditKey(key);
    if (key == ImGuiKey_None || native) {
        return;
    }

    if (event.repeat && io.ConfigKeyRepeatFromBackend) {
        io.AddKeyRepeatEvent(key);
    } else {
        io.AddKeyEvent(key, event.down);
    }
}

void Backend::handleText(const TextEvent& event) {
    makeCurrent();
    switch (event.kind) {
    case TextEvent::Kind::Character:
        if (!textSession->isNativeEditing() && event.character >= 32 && event.character != 127) {
            ImGui::GetIO().AddInputCharacter(static_cast<unsigned int>(event.character));
        }

        break;
    case TextEvent::Kind::Edit:
        textSession->receiveEdit(event.edit);
        break;
    case TextEvent::Kind::Action:
        handleTextAction(event);
        break;
    case TextEvent::Kind::Autofill:
        textSession->receiveAutofill(event.edit);
        break;
    case TextEvent::Kind::Command:
        runEditCommand(event.edit.field, event.command);
        break;
    }
}

// A command answers only the field that edits when the person picks it.
void Backend::runEditCommand(std::uint64_t field, platform::TextInput::EditCommand command) {
    if (field == 0 || field != textSession->getActiveField()) {
        return;
    }

    if (command != platform::TextInput::EditCommand::Paste) {
        textSession->receiveCommand(command);
        return;
    }

    // clang-format off
    std::function<void(platform::SystemAnswer, std::string)> paste = [this, field](platform::SystemAnswer answer, std::string text) {
        if (answer.state == platform::SystemAnswer::State::Granted) {
            textSession->receivePaste(field, std::move(text));
        }
    };
    // clang-format on
    system.readClipboard(lifetime.getLifetime().guard(std::move(paste)));
}

// A window that loses the focus never hears the fingers leave the trackpad, so they count as gone.
void Backend::setFocused(bool value) {
    makeCurrent();
    ImGui::GetIO().AddFocusEvent(value);
    if (!value) {
        scrollArbiter->addWheel({}, true, platform::Event::ScrollPhase::Ended);
    }
}

void Backend::setKeyboardArea(const math::Rect& designArea) {
    textSession->setKeyboardFrame(designArea.isEmpty() ? math::Rect{} : math::Rect::fromMinMax(toUi(designArea.getMin()), toUi(designArea.getMax())));
}

void Backend::handlePointer(const PointerEvent& event) {
    queuePointer(event, true);
}

void Backend::recordPointer(const PointerEvent& event) {
    queuePointer(event, false);
}

void Backend::queuePointer(const PointerEvent& event, bool imgui) {
    makeCurrent();
    queueingForImGui = imgui;
    if (event.device == PointerEvent::Device::Touch) {
        handleTouch(event);
    } else {
        handleMouse(event);
    }

    queueingForImGui = true;
}

// A pen moves the pointer of ImGui as the mouse does.
void Backend::handleMouse(const PointerEvent& event) {
    using Kind = PointerEvent::Kind;
    switch (event.kind) {
    case Kind::Move:
        pointerPosition = event.framebufferPosition;
        pushPointer({.kind = PointerFrame::Input::Kind::Position, .device = event.device, .position = event.position});
        break;
    case Kind::Down:
    case Kind::Up:
    case Kind::Cancel:
        if (event.kind == Kind::Down) {
            ++pressCount;
        }

        pointerPosition = event.framebufferPosition;
        pushPointer({.kind = PointerFrame::Input::Kind::Position, .device = event.device, .position = event.position});
        pushPointer({.kind = PointerFrame::Input::Kind::Button, .device = event.device, .button = event.button, .down = event.kind == Kind::Down});
        break;
    case Kind::Wheel: {
        // Shift turns a wheel that only scrolls up and down sideways for the components, as macOS does for every app, and the ImGui windows of the app take the scroll as it came in steps of ImGui, since ImGui turns it with Shift itself.
        const bool sideways = !event.preciseScroll && event.modifiers.shift && event.scroll.x == 0.0F;
        scrollArbiter->addWheel(sideways ? math::Vec2{event.scroll.y, 0.0F} : event.scroll, event.preciseScroll, event.scrollPhase);
        const math::Vec2 steps = event.preciseScroll ? event.scroll / (pointsPerUnit * kImGuiScrollFonts * kBaseFontSize) : event.scroll;
        if (!steps.isZero()) {
            pushPointer({.kind = PointerFrame::Input::Kind::Wheel, .device = event.device, .wheel = steps});
        }

        break;
    }
    case Kind::Leave:
        pushPointer({.kind = PointerFrame::Input::Kind::Position, .device = event.device});
        pointerPosition.reset();
        break;
    case Kind::Enter:
        break;
    }
}

// ImGui follows one pointer, so the first finger down drives it until it lifts and other fingers stay with the app. While a field edits, a finger that presses outside it is held from the pointer of the UI, so the editing never ends at the press: the areas scroll under it and the field keeps editing, and only a finger that lifts within the slop presses, as a tap that ends the editing and presses what it tapped. A finger on a handle of the field or on the edit menu of the UI belongs to that control alone and never presses.
void Backend::handleTouch(const PointerEvent& event) {
    const PointerFrame::Input place{.kind = PointerFrame::Input::Kind::Position, .device = PointerEvent::Device::Touch, .position = event.position};
    const PointerFrame::Input press{.kind = PointerFrame::Input::Kind::Button, .device = PointerEvent::Device::Touch, .down = true};
    switch (event.kind) {
    case PointerEvent::Kind::Down:
        ++pressCount;
        if (primaryTouch && event.id != *primaryTouch) {
            touchShared = true;
        }

        if (!primaryTouch) {
            primaryTouch = event.id;
            touchShared = false;
            touchReachesImGui = queueingForImGui;
            pointerPosition = event.framebufferPosition;
            pushPointer(place);

            fingerOnEditingControl = textSession->isOnEditingControl(event.position);
            if (fingerOnEditingControl) {
                break;
            }

            if (textSession->getActiveField() != 0 && !textSession->getFieldBounds().contains(event.position)) {
                scrollArbiter->holdFinger(event.position);
            } else {
                pushPointer(press);
            }
        }

        break;
    case PointerEvent::Kind::Move:
        if (primaryTouch == event.id) {
            pointerPosition = event.framebufferPosition;
            pushPointer(place);
            scrollArbiter->moveFinger(event.position);
        }

        break;
    case PointerEvent::Kind::Up:
    case PointerEvent::Kind::Cancel: {
        if (primaryTouch != event.id) {
            break;
        }

        // The release happens where the finger lifted, and the pointer leaves with the finger in the next frame, so nothing stays hovered. A held finger that lifts within the slop presses there as a tap, and each release keeps whether it taps until a frame reads it.
        if (fingerOnEditingControl) {
            pushPointer(place);
            pushPointer({.kind = PointerFrame::Input::Kind::Position, .device = PointerEvent::Device::Touch});
            pointerPosition.reset();
            primaryTouch.reset();
            fingerOnEditingControl = false;
            break;
        }

        const bool lifted = event.kind == PointerEvent::Kind::Up;
        const bool held = scrollArbiter->isHoldingFinger();
        const bool tapped = scrollArbiter->releaseFinger() && !touchShared && lifted;
        pushPointer(place);

        if (tapped) {
            pushPointer(press);
        }

        if (!held || tapped) {
            PointerFrame::Input release = press;
            release.down = false;
            pushPointer(release, tapped || (!touchShared && lifted));
        }

        pushPointer({.kind = PointerFrame::Input::Kind::Position, .device = PointerEvent::Device::Touch});
        pointerPosition.reset();
        primaryTouch.reset();
        break;
    }
    case PointerEvent::Kind::Wheel:
    case PointerEvent::Kind::Enter:
    case PointerEvent::Kind::Leave:
        break;
    }
}

void Backend::pushPointer(const PointerFrame::Input& input, bool tap) {
    pointerQueue->push({.input = input, .tap = tap, .imgui = queueingForImGui}, pointer);
}

// The inputs of the pointer that ImGui reads in this frame, after the keys and the text already in its queue, fill the pointer frame and reach ImGui as one group, which ImGui reads whole in this frame. ImGui sees a pointer that a GUI took away from its windows and hears none of its buttons or wheel. A finger that lifted in the group keeps whether it taps for the frame.
void Backend::takePointerInputs(float seconds) {
    const PointerQueue::Trickle trickle = PointerQueue::readImGui(*imguiContext);
    ImGuiIO& io = imguiContext->IO;
    liftedTap.reset();
    for (const PointerQueue::Entry& entry : pointerQueue->take(trickle, pointer)) {
        const PointerFrame::Input& input = entry.input;
        pointer.apply(input);
        io.AddMouseSourceEvent(input.device == PointerEvent::Device::Touch ? ImGuiMouseSource_TouchScreen : ImGuiMouseSource_Mouse);
        if (!entry.imgui) {
            if (input.kind == PointerFrame::Input::Kind::Position) {
                io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
            }

            continue;
        }

        switch (input.kind) {
        case PointerFrame::Input::Kind::Position: {
            const math::Vec2 place = input.position.value_or(math::Vec2{-FLT_MAX, -FLT_MAX});
            io.AddMousePosEvent(place.x, place.y);
            break;
        }
        case PointerFrame::Input::Kind::Button:
            io.AddMouseButtonEvent(static_cast<int>(input.button), input.down);
            if (input.device == PointerEvent::Device::Touch && !input.down) {
                liftedTap = entry.tap;
            }

            break;
        case PointerFrame::Input::Kind::Wheel:
            io.AddMouseWheelEvent(input.wheel.x, input.wheel.y);
            break;
        }
    }

    if (trickle.focusLost) {
        pointer.clear();
    }

    pointer.advance(seconds);
}

// Tab moves on to the next control, as a physical keyboard does, while the editor of the field applies a submit, cancel or dismiss itself. A return key labelled `next` moves the editing to the next field of the form, as the keyboards of phones do, and submits the field that is the last of its form.
void Backend::handleTextAction(const TextEvent& event) {
    const ImGuiID field = textSession->getActiveField();
    if (field == 0 || event.edit.field != field) {
        return;
    }

    const platform::TextInput::Action action = event.action;
    const bool returnsToNext = action == platform::TextInput::Action::Submit && textSession->getOptions().returnKey == platform::TextInput::ReturnKey::Next;
    if (returnsToNext && textSession->focusNextField()) {
        return;
    }

    if (action != platform::TextInput::Action::Next) {
        textSession->receiveAction(action);
        return;
    }

    ImGuiIO& io = ImGui::GetIO();
    io.AddKeyEvent(ImGuiKey_Tab, true);
    io.AddKeyEvent(ImGuiKey_Tab, false);
}

void Backend::closeAbandonedPopups() {
    const ImGuiContext& state = *GImGui;
    for (int level = 0; level < state.OpenPopupStack.Size; ++level) {
        const ImGuiWindow* window = state.OpenPopupStack[level].Window;
        if (window != nullptr && !window->Active) {
            ImGui::ClosePopupToLevel(level, true);
            return;
        }
    }
}

void Backend::feedGamepad(const input::Input& input, const NavigationInput& navigation, const std::bitset<NavigationInput::kActionCount>& withheld) {
    ImGuiIO& io = ImGui::GetIO();
    constexpr std::array<std::pair<NavigationInput::Action, ImGuiKey>, 6> kNavigation{{
        {NavigationInput::Action::Accept, ImGuiKey_GamepadFaceDown},
        {NavigationInput::Action::Cancel, ImGuiKey_GamepadFaceRight},
        {NavigationInput::Action::Left, ImGuiKey_GamepadDpadLeft},
        {NavigationInput::Action::Right, ImGuiKey_GamepadDpadRight},
        {NavigationInput::Action::Up, ImGuiKey_GamepadDpadUp},
        {NavigationInput::Action::Down, ImGuiKey_GamepadDpadDown},
    }};

    // While a text field takes text, the keys that type it never press the navigation actions they are bound to, so Space types a space and Enter starts a new line, while gamepad buttons still accept and cancel.
    // clang-format off
    const auto typed = [&](NavigationInput::Action action) {
        if (!io.WantTextInput) {
            return false;
        }

        for (const input::ActionMap::Binding& binding : navigation.getBindings(action)) {
            if (binding.source == input::ActionMap::Binding::Source::Key && input.isKeyDown(binding.key)) {
                return true;
            }
        }

        return false;
    };
    // clang-format on

    for (const auto& [action, key] : kNavigation) {
        io.AddKeyEvent(key, navigation.isDown(action) && !withheld.test(static_cast<std::size_t>(action)) && !typed(action));
    }

    // The other buttons and the triggers come from the first connected gamepad that the UI hears, for the windows ImGui navigates itself.
    std::optional<std::size_t> pad;
    for (std::size_t index = 0; index < input::Input::kMaxGamepads && !pad; ++index) {
        if (input.getGamepad(index).connected && navigation.readsGamepad(index)) {
            pad = index;
        }
    }

    constexpr std::array<std::pair<input::GamepadButton, ImGuiKey>, 8> kButtons{{
        {input::GamepadButton::West, ImGuiKey_GamepadFaceLeft},
        {input::GamepadButton::North, ImGuiKey_GamepadFaceUp},
        {input::GamepadButton::LeftShoulder, ImGuiKey_GamepadL1},
        {input::GamepadButton::RightShoulder, ImGuiKey_GamepadR1},
        {input::GamepadButton::Back, ImGuiKey_GamepadBack},
        {input::GamepadButton::Start, ImGuiKey_GamepadStart},
        {input::GamepadButton::LeftStick, ImGuiKey_GamepadL3},
        {input::GamepadButton::RightStick, ImGuiKey_GamepadR3},
    }};

    for (const auto& [button, key] : kButtons) {
        io.AddKeyEvent(key, pad && input.isGamepadDown(*pad, button));
    }

    // clang-format off
    const auto analog = [&](ImGuiKey key, float value) {
        const float amount = std::clamp(value, 0.0F, 1.0F);
        io.AddKeyAnalogEvent(key, amount > 0.1F, amount);
    };
    // clang-format on

    analog(ImGuiKey_GamepadL2, pad ? input.getGamepadAxis(*pad, input::GamepadAxis::LeftTrigger) : 0.0F);
    analog(ImGuiKey_GamepadR2, pad ? input.getGamepadAxis(*pad, input::GamepadAxis::RightTrigger) : 0.0F);
}

void Backend::beginFrame(float deltaSeconds, const graphics::Viewport& viewport, const input::Input& input, const NavigationInput& navigation, const std::bitset<NavigationInput::kActionCount>& withheld) {
    makeCurrent();
    ImGuiIO& io = ImGui::GetIO();
    if (frameActive) {
        // Recovery closes whatever the failed script left open without raising the assertions it would otherwise hit.
        io.ConfigErrorRecoveryEnableAssert = false;
        ImGui::ErrorRecoveryTryToRecoverState(&recovery->state);
        ImGui::EndFrame();
        io.ConfigErrorRecoveryEnableAssert = true;
        frameActive = false;
    }

    const math::Rect visible = viewport.getVisibleRect();
    density = viewport.getPixelsPerUnit() * scale;
    pointsPerUnit = std::min(density.x, density.y) / window.getDpiScale();
    scrollArbiter->setPointsPerUnit(pointsPerUnit);
    origin = visible.getMin();
    noticeSafeArea(viewport);

    // The pointer keeps its place on the screen when design space moves under it, such as after the app changes its scaling.
    if (pointerPosition) {
        pushPointer({.kind = PointerFrame::Input::Kind::Position, .device = pointerQueue->getDevice(), .position = toUi(viewport.toDesign(*pointerPosition))});
    }

    // ImGui measures the tolerance of its curves and the fringe that fades its edges in the pixels of the framebuffer scale, so every curve it draws stays within a fraction of a pixel of the true curve and fades over one pixel.
    io.DisplaySize = {visible.width / scale, visible.height / scale};
    io.DisplayFramebufferScale = {density.x, density.y};
    io.DeltaTime = std::max(deltaSeconds, 1.0F / 1000.0F);

    // The presses and releases of this frame reach the pointer frame now, so a press that lets go now still holds the UI in place for the frame of its release. A held finger holds it too, and so do the presses still in the queue, such as the tap of a held finger that lifted.
    const bool pointerDown = pointer.isAnyDown() || pointerQueue->hasButton() || scrollArbiter->isHoldingFinger();
    textSession->beginFrame(viewport, scale, scrollArbiter->getDragSlop(), deltaSeconds, pointerDown);
    closeAbandonedPopups();
    takePointerInputs(io.DeltaTime);
    feedGamepad(input, navigation, withheld);

    touchControls.clear();
    requestedCursor.reset();
    frameTextures.clear();
    player.beginFrame();
    paint.beginFrame();
    fades.clear();
    effects.clear();
    renderedLists.clear();
    deferredLists.clear();
    ImGui::NewFrame();
    yieldFocusToPress();
    releaseLiftedTouch();
    dragKeeper = 0;
    immediateWindows.clear();
    scrollArbiter->beginFrame(deltaSeconds, pointer);
    ImGui::ErrorRecoveryStoreState(&recovery->state);
    frameActive = true;
}

bool Backend::isPointerIn(const math::Rect& area) const {
    const std::optional<math::Vec2> place = pointer.getPosition();
    if (!place) {
        return false;
    }

    const ImRect& clip = imguiContext->CurrentWindow->ClipRect;
    const math::Rect shown = math::Rect::fromMinMax(math::Vec2::max(area.getMin(), {clip.Min.x, clip.Min.y}), math::Vec2::min(area.getMax(), {clip.Max.x, clip.Max.y}));
    return shown.contains(*place);
}

std::optional<math::Rect> Backend::placeTooltip(math::Vec2 size) {
    const std::optional<ImVec2> pointed = getTooltipReference();
    if (!pointed) {
        return std::nullopt;
    }

    // A tooltip of a hover measures from one point after the pointer, and one that showed in the frame before tries its side first, so it never flips back and forth by an edge of the display.
    const math::Vec2 reference{pointed->x + kTooltipHoverShift, pointed->y};
    const int frame = imguiContext->FrameCount;
    if (tooltipFrame != frame - 1) {
        tooltipSide.reset();
    }
    tooltipFrame = frame;

    // A finger hides what lies under it, so its tooltip hangs above it, and a tooltip of a mouse or a pen lies below and after the arrow of the cursor.
    const float cursorScale = imguiContext->Style.MouseCursorScale;
    PopupPlacement::Request request{.size = size, .area = getPopupArea()};
    if (pointer.isTouch()) {
        request.anchor = {reference.x, reference.y, 0.0F, 0.0F};
        request.side = tooltipSide.value_or(PopupPlacement::Side::Top);
        request.align = PopupPlacement::Align::Center;
        request.gap = kTooltipFingerGap * cursorScale;
    } else {
        request.anchor = {reference.x + kTooltipMouseGapX * cursorScale, reference.y - kTooltipClearBeforeY, 0.0F, kTooltipClearBeforeY + kTooltipMouseGapY * cursorScale};
        request.side = tooltipSide.value_or(PopupPlacement::Side::Bottom);
    }

    const PopupPlacement::Placement placement = PopupPlacement::place(request);
    tooltipSide = placement.side;
    return placement.frame;
}

void Backend::placeDragTooltip() const {
    const std::optional<ImVec2> reference = getTooltipReference();
    if (!reference) {
        return;
    }

    const float cursorScale = imguiContext->Style.MouseCursorScale;
    if (pointer.isTouch()) {
        ImGui::SetNextWindowPos({reference->x, reference->y - kTooltipFingerGap * cursorScale}, ImGuiCond_Always, {0.5F, 1.0F});
        return;
    }

    ImGui::SetNextWindowPos({reference->x + kTooltipMouseGapX * cursorScale, reference->y + kTooltipMouseGapY * cursorScale});
}

// A tooltip measures from the pointer rounded down to a whole point, as Dear ImGui rounds the mouse, so its text stays on whole points.
std::optional<ImVec2> Backend::getTooltipReference() const {
    const std::optional<math::Vec2> place = pointer.getPosition();
    if (!place) {
        return std::nullopt;
    }

    return ImFloor(ImVec2{place->x, place->y});
}

math::Rect Backend::getDisplayRect() const noexcept {
    const ImGuiIO& io = imguiContext->IO;
    return {0.0F, 0.0F, io.DisplaySize.x, io.DisplaySize.y};
}

void Backend::noteGuiWindow(ImGuiID id) {
    if (std::ranges::find(guiWindowsDrawing, id) == guiWindowsDrawing.end()) {
        guiWindowsDrawing.push_back(id);
    }
}

void Backend::markImmediateWindow() {
    immediateWindows.push_back(ImGui::GetCurrentWindow()->RootWindow->ID);
}

// The item that a finger pressed follows it when the item keeps the drag, when it drags and drops, or when it lies in an ImGui window of the app, which keeps the behavior of ImGui.
bool Backend::isFollowingTouch() const {
    const ImGuiContext& state = *imguiContext;
    if (state.ActiveId == dragKeeper || state.DragDropActive || state.ActiveIdWindow == nullptr) {
        return true;
    }

    return std::ranges::find(immediateWindows, state.ActiveIdWindow->RootWindow->ID) != immediateWindows.end();
}

// A finger that travels past the slop, that shares the screen or that drags an area, such as one that caught gliding content, is a swipe, a drag or a pinch, never a tap, so the item of a window of ImGui that it pressed lets it go unless the item follows it, the way a touch screen tells taps from gestures. A field being edited keeps editing while the finger scrolls the area around it.
void Backend::releaseTravelledTouch() {
    if (!primaryTouch || !touchReachesImGui || imguiContext->ActiveId == 0 || isFollowingTouch()) {
        return;
    }

    const bool scrolling = scrollArbiter->hasDragArea() && !imguiContext->IO.WantTextInput;
    if (touchShared || scrolling || pointer.getTravel().getLength() >= scrollArbiter->getDragSlop()) {
        ImGui::ClearActiveID();
    }
}

// A finger that lifted in this frame lets go of its item before the item reads the release, when the system cancelled the finger, it shared the screen or it travelled past the slop in the last frame it moved. The pointer stays where the finger lifted, so a lifted item lands and a node reports its release there.
void Backend::releaseLiftedTouch() {
    if (!liftedTap || imguiContext->ActiveId == 0 || isFollowingTouch()) {
        return;
    }

    const PointerFrame::Button& left = pointer.getButton();
    const float travelled = std::max(left.travelSquared, pointer.getTravel().getLengthSquared());
    const float slop = scrollArbiter->getDragSlop();
    if (!*liftedTap || travelled >= slop * slop) {
        ImGui::ClearActiveID();
    }
}

// The focus that a GUI asks for lands in the frame after it asked, and a press of the person in that frame chose a control of its own, which keeps the press instead of the control that the GUI asked for, as in native toolkits.
void Backend::yieldFocusToPress() {
    ImGuiContext& state = *imguiContext;
    if (!pointer.hasAnyBegun() || (state.NavActivateFlags & ImGuiActivateFlags_FromFocusApi) == 0) {
        return;
    }

    state.NavActivateId = 0;
    state.NavActivateDownId = 0;
    state.NavActivatePressedId = 0;
    state.NavActivateFlags = ImGuiActivateFlags_None;
}

void Backend::addTouchControl(const math::Rect& area) {
    touchControls.push_back(math::Rect::fromMinMax(toDesign(area.getMin()), toDesign(area.getMax())));
}

bool Backend::isSettling() const {
    const ImGuiContext& state = *imguiContext;
    if (!state.InputEventsQueue.empty() || !pointerQueue->empty() || state.NavMoveSubmitted || state.NavMoveScoringItems || state.NavInitRequest) {
        return true;
    }

    // A text field of ImGui that edits blinks its caret with the time of the frames.
    if (state.ActiveId != 0 && state.ActiveId == state.InputTextState.ID) {
        return true;
    }

    return textSession->isLifting() || scrollArbiter->isWaitingForPause();
}

// ImGui answers for the mouse over its own windows and for the items of those windows that it holds, while the GUIs answer for the windows they drew in, which ImGui sees away from them.
bool Backend::isUsingPointer() const {
    const ImGuiContext& state = *imguiContext;
    if (!state.IO.WantCaptureMouse || pointer.isTouch()) {
        return false;
    }

    const bool overWindow = isImGuiWindow(state.HoveredWindow);
    const bool holdsItem = state.ActiveId != 0 && isImGuiWindow(state.ActiveIdWindow);
    return overWindow || holdsItem;
}

bool Backend::isImGuiWindow(const ImGuiWindow* candidate) const {
    return candidate != nullptr && std::ranges::find(guiWindows, candidate->RootWindow->ID) == guiWindows.end();
}

// The router asks between frames of ImGui, where the windows that are active and the windows the GUIs drew in are those of the last frame, which is what the person saw.
bool Backend::coversPoint(math::Vec2 point) const {
    const ImGuiWindow* hovered = findWindowAt(point);
    if (hovered == nullptr) {
        return imguiContext->OpenPopupStack.Size > 0;
    }

    return findPointerWindow(point) == 0 || isImGuiWindow(hovered);
}

// A popup keeps the pointer from every window that is not an open popup, as Dear ImGui keeps the items under it from the pointer.
std::uint32_t Backend::findPointerWindow(math::Vec2 point) const {
    const ImGuiWindow* hovered = findWindowAt(point);
    if (hovered == nullptr) {
        return 0;
    }

    const ImGuiWindow* root = hovered->RootWindow;
    const ImVector<ImGuiPopupData>& popups = imguiContext->OpenPopupStack;
    const bool inPopup = std::ranges::any_of(popups, [root](const ImGuiPopupData& popup) { return popup.Window == root; });
    if (!popups.empty() && !inPopup) {
        return 0;
    }

    return root->ID;
}

// The windows lie in the order ImGui shows them, from the back, and a window that takes no mouse input, such as the one of the GUIs under a presentation, lets the pointer through. The windows of the last frame are the active ones between frames and those that were active once a frame of ImGui began, so the layer finds them at the start of a frame too.
const ImGuiWindow* Backend::findWindowAt(math::Vec2 point) const {
    const ImVec2 place{point.x, point.y};
    for (int index = imguiContext->Windows.Size - 1; index >= 0; --index) {
        const ImGuiWindow* candidate = imguiContext->Windows[index];
        const bool drawn = frameActive ? candidate->WasActive : candidate->Active;
        const bool shown = drawn && !candidate->Hidden && (candidate->Flags & ImGuiWindowFlags_NoMouseInputs) == 0;
        if (shown && candidate->OuterRectClipped.Contains(place)) {
            return candidate;
        }
    }

    return nullptr;
}

bool Backend::isUsingKeyboard() const {
    return imguiContext->IO.WantCaptureKeyboard;
}

// The segment keeps the clip of the window at this point, which tools read back with `inspect`.
void Backend::addSegment(const DrawListPlayer::Segment& segment) {
    const ImVec4 clip = ImGui::GetWindowDrawList()->_CmdHeader.ClipRect;
    DrawListPlayer::Segment placed = segment;
    placed.placeClip = math::Rect::fromMinMax({clip.x, clip.y}, {clip.z, clip.w});
    record(WindowPaint::Kind::Segment, player.add(placed));
}

void Backend::beginInert() {
    ImGui::PushItemFlag(ImGuiItemFlags_Disabled, true);
}

void Backend::endInert() {
    ImGui::PopItemFlag();
}

void Backend::pushFade(const Fade& fade) {
    fades.push_back(fade);
    record(WindowPaint::Kind::PushFade, fades.size() - 1);
}

void Backend::popFade() {
    record(WindowPaint::Kind::PopFade, 0);
}

std::size_t Backend::pushEffect(std::shared_ptr<const NodeEffect> effect) {
    const bool grouped = effect->grouped;
    effects.push_back(std::move(effect));
    const std::size_t index = effects.size() - 1;
    if (grouped) {
        record(WindowPaint::Kind::PushGroup, index);
    }

    return index;
}

void Backend::popEffect(std::size_t index) {
    if (effects[index]->grouped) {
        record(WindowPaint::Kind::PopGroup, index);
    }
}

void Backend::pushEffectClip(std::size_t index) {
    record(WindowPaint::Kind::PushEffectClip, index);
}

void Backend::popEffectClip(std::size_t index) {
    record(WindowPaint::Kind::PopEffectClip, index);
}

// The count of indices places the command among the triangles of the window, which holds only while ImGui draws the window into one channel, since a split list joins its channels in another order once it merges them.
void Backend::record(WindowPaint::Kind kind, std::size_t index) {
    const ImDrawList& list = *ImGui::GetWindowDrawList();
    if (list._Splitter._Count > 1) {
        throw std::logic_error("Haylen hit an internal error while it drew the interface. Please report it.");
    }

    const ImVec4 clip = list._CmdHeader.ClipRect;
    const math::Rect area = math::Rect::fromMinMax({clip.x, clip.y}, {clip.z, clip.w});
    paint.record(&list, {.kind = kind, .index = index, .clip = area, .meshEnd = static_cast<std::size_t>(list.IdxBuffer.Size)});
}

ImTextureRef Backend::getTextureReference(const graphics::Texture& texture) {
    const ImTextureID id = kAppTextureBit | texture.getId();

    if (std::ranges::none_of(frameTextures, [&texture](const graphics::Texture& shown) { return shown.getId() == texture.getId(); })) {
        frameTextures.push_back(texture);
    }

    return ImTextureRef(id);
}

const graphics::Texture* Backend::findTexture(ImTextureID id) const {
    if ((id & kAppTextureBit) != 0) {
        const auto shown = std::ranges::find_if(frameTextures, [id](const graphics::Texture& texture) { return (kAppTextureBit | texture.getId()) == id; });
        return shown != frameTextures.end() ? &*shown : nullptr;
    }

    const auto found = atlasTextures.find(id);
    return found != atlasTextures.end() ? &found->second : nullptr;
}

// ImGui gathers the changes of an atlas since the last frame in one box, which is all the GPU receives. The pixels of an atlas of colors are the texture as it is, and an atlas of coverage expands into colors first.
void Backend::updateAtlas(ImTextureData& texture) {
    const graphics::Texture& atlas = atlasTextures.at(texture.TexID);
    const ImTextureRect& box = texture.UpdateRect;
    const graphics::Device::Region changed{box.x, box.y, box.w, box.h};
    if (texture.Format == ImTextureFormat_RGBA32) {
        const std::span pixels(static_cast<const std::uint8_t*>(texture.GetPixels()), static_cast<std::size_t>(texture.GetSizeInBytes()));
        device.updateTexture(atlas, pixels, changed);
        return;
    }

    device.updateTexture(atlas, toImage(texture).getPixels(), changed);
}

void Backend::updateTextures(ImDrawData& data) {
    if (data.Textures == nullptr) {
        return;
    }

    for (ImTextureData* texture : *data.Textures) {
        switch (texture->Status) {
        case ImTextureStatus_WantCreate: {
            const ImTextureID id = nextAtlasTexture++;
            atlasTextures.emplace(id, device.createDynamicTexture(toImage(*texture), {.filter = graphics::Texture::Filter::Linear}));
            texture->SetTexID(id);
            texture->SetStatus(ImTextureStatus_OK);
            break;
        }
        case ImTextureStatus_WantUpdates:
            updateAtlas(*texture);
            texture->SetStatus(ImTextureStatus_OK);
            break;
        case ImTextureStatus_WantDestroy:
            if (texture->UnusedFrames > 0) {
                atlasTextures.erase(texture->TexID);
                texture->SetTexID(ImTextureID_Invalid);
                texture->SetStatus(ImTextureStatus_Destroyed);
            }

            break;
        default:
            break;
        }
    }
}

void Backend::render(graphics2d::Renderer2D& renderer) {
    makeCurrent();

    if (!frameActive) {
        return;
    }

    releaseTravelledTouch();
    ImGui::Render();
    frameActive = false;
    std::swap(guiWindows, guiWindowsDrawing);
    guiWindowsDrawing.clear();

    ImDrawData& data = *ImGui::GetDrawData();
    updateTextures(data);

    // Text fields of the UI edit through the text session, while other ImGui text inputs, such as those of `haylen.imgui`, type through the plain keyboard that it holds for them.
    textSession->publish(imguiContext->PlatformImeData.WantTextInput);

    // ImGui starts every frame with the arrow, which the items of its windows and the controls of the GUIs under the pointer change.
    const platform::Window::Cursor wanted = requestedCursor ? *requestedCursor : toCursor(ImGui::GetMouseCursor());
    if (wanted != cursor) {
        cursor = wanted;
        window.setCursor(wanted);
    }

    collectFrame(frameLists);
    drawLists(renderer, frameLists);
}

// The windows draw in the order that ImGui stacks them, the tooltips over every other window, between the lists that ImGui draws under and over every window. The windows that hold only the paint of the GUIs draw too, which the draw data of ImGui leaves out since their own lists are empty.
void Backend::collectFrame(std::vector<const ImDrawList*>& lists) const {
    lists.clear();
    lists.push_back(ImGui::GetBackgroundDrawList());
    for (const bool tooltips : {false, true}) {
        for (const ImGuiWindow* stacked : imguiContext->Windows) {
            const bool tooltip = (stacked->Flags & ImGuiWindowFlags_Tooltip) != 0;
            if ((stacked->Flags & ImGuiWindowFlags_ChildWindow) == 0 && tooltip == tooltips) {
                collectLists(*stacked, lists);
            }
        }
    }

    lists.push_back(ImGui::GetForegroundDrawList());
}

// The windows that began inside the root, such as its popups and the flights of its shared elements, draw over it in the order of the windows.
void Backend::renderWindow(graphics2d::Renderer2D& renderer, const ImGuiWindow& root) {
    makeCurrent();
    drawnLists.clear();
    collectLists(root, drawnLists);

    for (const ImGuiWindow* begun : GImGui->Windows) {
        if (begun != &root && (begun->Flags & ImGuiWindowFlags_ChildWindow) == 0 && beganInside(*begun, root)) {
            collectLists(*begun, drawnLists);
        }
    }

    drawLists(renderer, drawnLists);
}

bool Backend::beganInside(const ImGuiWindow& window, const ImGuiWindow& root) noexcept {
    for (const ImGuiWindow* parent = window.ParentWindowInBeginStack; parent != nullptr; parent = parent->ParentWindowInBeginStack) {
        if (parent == &root) {
            return true;
        }
    }

    return false;
}

void Backend::beginDeferring(const void* group) {
    deferringGroup = group;
    deferredFrom = imguiContext->WindowsActiveCount;
}

// Every window that began since `beginDeferring` has an order of this frame from that count on, whether it is a child window, a popup or the window of a component.
void Backend::endDeferring() {
    for (const ImGuiWindow* begun : imguiContext->Windows) {
        if (begun->Active && begun->BeginOrderWithinContext >= deferredFrom) {
            deferredLists.push_back({.group = deferringGroup, .list = begun->DrawList});
        }
    }
}

// The deferred windows draw in the order that ImGui stacks them, so they cover each other as they would have in the frame.
void Backend::renderDeferred(graphics2d::Renderer2D& renderer, const void* group) {
    const auto inGroup = [group](const DeferredList& deferred) { return deferred.group == group; };
    if (std::ranges::none_of(deferredLists, inGroup)) {
        return;
    }

    makeCurrent();
    drawnLists.clear();
    collectFrame(frameLists);
    for (const ImDrawList* list : frameLists) {
        if (std::ranges::any_of(deferredLists, [&](const DeferredList& deferred) { return deferred.group == group && deferred.list == list; })) {
            drawnLists.push_back(list);
        }
    }

    std::erase_if(deferredLists, inGroup);
    drawLists(renderer, drawnLists);
}

void Backend::collectLists(const ImGuiWindow& window, std::vector<const ImDrawList*>& lists) {
    if (!window.Active || window.Hidden) {
        return;
    }

    lists.push_back(window.DrawList);
    for (const ImGuiWindow* child : window.DC.ChildWindows) {
        collectLists(*child, lists);
    }
}

// A command whose texture never reached the GPU, such as an atlas that the frame creates and a window drawn before the frame ends uses, draws nothing.
void Backend::drawLists(graphics2d::Renderer2D& renderer, std::span<const ImDrawList* const> lists) {
    const bool empty = std::ranges::all_of(lists, [this](const ImDrawList* list) { return list->VtxBuffer.Size == 0 && paint.find(list).empty(); });
    if (empty) {
        return;
    }

    // The canvas maps UI coordinates to the visible area at the scale of the UI, so the meshes of ImGui and the draws of the components keep their UI coordinates. The debug drawings, in the units of the worlds of the app, stay out of it.
    graphics2d::Camera camera;
    camera.anchor = graphics2d::Camera::Anchor::TopLeft;
    camera.setZoom({scale, scale});
    renderer.beginWorld(camera, {.debugDrawings = false});
    rendering = &renderer;

    for (const ImDrawList* list : lists) {
        drawList(*list);
    }

    rendering = nullptr;
}

// A list draws once a frame, so a window drawn before the frame ends is left out when the lists of ImGui reach it, and a deferred list waits for `renderDeferred`. The paint that the GUIs recorded into the window draws between the triangles that ImGui drew there before and after it.
void Backend::drawList(const ImDrawList& list) {
    const bool deferred = std::ranges::find(deferredLists, &list, &DeferredList::list) != deferredLists.end();
    if (deferred || std::ranges::find(renderedLists, &list) != renderedLists.end()) {
        return;
    }

    renderedLists.push_back(&list);
    std::size_t drawn = 0;
    for (const WindowPaint::Command& command : paint.find(&list)) {
        drawMeshes(list, drawn, command.meshEnd);
        drawn = command.meshEnd;
        replay(command);
    }

    drawMeshes(list, drawn, static_cast<std::size_t>(list.IdxBuffer.Size));
}

void Backend::replay(const WindowPaint::Command& command) {
    graphics2d::Renderer2D& renderer = *rendering;
    switch (command.kind) {
    case WindowPaint::Kind::Segment: {
        player.take(command.index);
        const DrawListPlayer::Segment& segment = player.getSegment(command.index);
        const math::Rect clip = DrawListPlayer::mapClip(segment, command.clip);
        if (!clip.isEmpty()) {
            player.play(renderer, segment, clip);
        }

        break;
    }
    case WindowPaint::Kind::PushFade:
        renderer.pushFade(fades[command.index].area, fades[command.index].edges);
        break;
    case WindowPaint::Kind::PopFade:
        renderer.popFade();
        break;
    case WindowPaint::Kind::PushGroup:
        // The group draws within the clip of the window around the node, so a blur or a shadow of a node in a scroll area stays inside the area.
        renderer.pushClip(command.clip);
        renderer.beginGroup(effects[command.index]->group);
        break;
    case WindowPaint::Kind::PopGroup:
        renderer.endGroup();
        renderer.popClip();
        break;
    case WindowPaint::Kind::PushEffectClip:
        pushEffectClip(renderer, *effects[command.index]);
        break;
    case WindowPaint::Kind::PopEffectClip:
        popEffectClip(renderer, *effects[command.index]);
        break;
    }
}

void Backend::drawMeshes(const ImDrawList& list, std::size_t first, std::size_t end) {
    for (const ImDrawCmd& command : list.CmdBuffer) {
        const std::size_t from = std::max<std::size_t>(command.IdxOffset, first);
        const std::size_t to = std::min<std::size_t>(command.IdxOffset + command.ElemCount, end);
        const ImTextureData* atlas = command.TexRef._TexData;
        const graphics::Texture* texture = atlas != nullptr && atlas->TexID == ImTextureID_Invalid ? nullptr : findTexture(command.GetTexID());
        const math::Rect clip = getClip(command);
        if (texture == nullptr || from >= to || clip.isEmpty()) {
            continue;
        }

        // Only the vertices of the indices in the range are copied, so each mesh uploads exactly what it draws.
        const std::span<const ImDrawIdx> used(list.IdxBuffer.Data + from, to - from);
        const auto [lowest, highest] = std::ranges::minmax(used);
        const std::size_t firstVertex = command.VtxOffset + lowest;
        meshVertices.clear();
        for (std::size_t index = firstVertex; index <= command.VtxOffset + highest; ++index) {
            const ImDrawVert& vertex = list.VtxBuffer[static_cast<int>(index)];
            meshVertices.push_back({.position = {vertex.pos.x, vertex.pos.y}, .uv = {vertex.uv.x, vertex.uv.y}, .color = toColor(vertex.col)});
        }

        meshIndices.clear();
        for (const ImDrawIdx index : used) {
            meshIndices.push_back(static_cast<std::uint32_t>(index - lowest));
        }

        rendering->pushClip(clip);
        // ImGui fades the edges of what it draws itself.
        rendering->drawMesh(*texture, meshVertices, meshIndices, {}, false);
        rendering->popClip();
    }
}

} // namespace haylen::ui
