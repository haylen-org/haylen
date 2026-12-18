#include "haylen/ui/Backend.hpp"

#include <algorithm>
#include <array>
#include <bitset>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <optional>
#include <ranges>
#include <stdexcept>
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
#include "ui/TextSession.hpp"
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

// ImGui copies the data of a callback into its draw list byte by byte, with no alignment, so the data is copied back out the same way.
template <typename Call> Call Backend::readCall(const ImDrawList* list, const ImDrawCmd* command) {
    Call call;
    std::memcpy(&call, list->_CallbacksDataBuf.Data + command->UserCallbackDataOffset, sizeof(call));
    return call;
}

math::Rect Backend::getClip(const ImDrawCmd& command) noexcept {
    return math::Rect::fromMinMax({command.ClipRect.x, command.ClipRect.y}, {command.ClipRect.z, command.ClipRect.w});
}

// Every mesh carries its own render state, so a request to reset it needs no work.
void Backend::resetRenderState(const ImDrawList*, const ImDrawCmd*) {}

// Replays a segment of a draw list at its place among the meshes, inside the clip of its command mapped where the transforms of the nodes around its window put it. Its data lives in the draw list, where ImGui points the command only once the frame ends, so a window drawn before that finds it by its offset.
void Backend::runSegment(const ImDrawList* list, const ImDrawCmd* command) {
    const auto call = readCall<SegmentCall>(list, command);
    Backend& owner = *call.owner;
    owner.player.take(call.index);
    const DrawListPlayer::Segment& segment = owner.player.getSegment(call.index);
    const math::Rect clip = DrawListPlayer::mapClip(segment, getClip(*command));
    if (clip.isEmpty()) {
        return;
    }

    owner.player.play(*owner.rendering, segment, clip);
}

// Draws a child window at its place among the meshes of its parent, before the lists of ImGui reach it.
void Backend::runChildCall(const ImDrawList* list, const ImDrawCmd* command) {
    const auto call = readCall<ChildCall>(list, command);
    call.owner->drawWindow(*call.window);
}

void Backend::runPushFade(const ImDrawList* list, const ImDrawCmd* command) {
    const auto call = readCall<FadeCall>(list, command);
    const Fade& fade = call.owner->fades[call.index];
    call.owner->rendering->pushFade(fade.area, fade.edges);
}

void Backend::runPopFade(const ImDrawList* list, const ImDrawCmd* command) {
    const auto call = readCall<FadeCall>(list, command);
    call.owner->rendering->popFade();
}

// The group draws within the clip of the window around the node, so a blur or a shadow of a node in a scroll area stays inside the area.
void Backend::runPushGroup(const ImDrawList* list, const ImDrawCmd* command) {
    const auto call = readCall<EffectCall>(list, command);
    const NodeEffect& effect = *call.owner->effects[call.index];
    graphics2d::Renderer2D& renderer = *call.owner->rendering;
    renderer.pushClip(getClip(*command));
    renderer.beginGroup(effect.group);
}

void Backend::runPopGroup(const ImDrawList* list, const ImDrawCmd* command) {
    const auto call = readCall<EffectCall>(list, command);
    graphics2d::Renderer2D& renderer = *call.owner->rendering;
    renderer.endGroup();
    renderer.popClip();
}

// A box whose corners all round alike clips through the rounded clip of the renderer, and any other shape through a mask of the box.
void Backend::runPushEffectClip(const ImDrawList* list, const ImDrawCmd* command) {
    const auto call = readCall<EffectCall>(list, command);
    const NodeEffect& effect = *call.owner->effects[call.index];
    graphics2d::Renderer2D& renderer = *call.owner->rendering;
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

void Backend::runPopEffectClip(const ImDrawList* list, const ImDrawCmd* command) {
    const auto call = readCall<EffectCall>(list, command);
    const NodeEffect& effect = *call.owner->effects[call.index];
    graphics2d::Renderer2D& renderer = *call.owner->rendering;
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
    }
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
    makeCurrent();
    if (event.device == PointerEvent::Device::Touch) {
        handleTouch(event);
    } else {
        handleMouse(event);
    }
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

// ImGui follows one pointer, so the first finger down drives it until it lifts and other fingers stay with the app. While a field edits, a finger that presses outside it is held from the pointer of the UI, so the editing never ends at the press: the areas scroll under it and the field keeps editing, and only a finger that lifts within the slop presses, as a tap that ends the editing and presses what it tapped.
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
            pointerPosition = event.framebufferPosition;
            pushPointer(place);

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
    pointerQueue->push({.input = input, .tap = tap}, pointer);
}

// The inputs of the pointer that ImGui reads in this frame, after the keys and the text already in its queue, fill the pointer frame and reach ImGui as one group, which ImGui reads whole in this frame. A finger that lifted in the group keeps whether it taps for the frame.
void Backend::takePointerInputs(float seconds) {
    const PointerQueue::Trickle trickle = PointerQueue::readImGui(*imguiContext);
    ImGuiIO& io = imguiContext->IO;
    liftedTap.reset();
    for (const PointerQueue::Entry& entry : pointerQueue->take(trickle, pointer)) {
        const PointerFrame::Input& input = entry.input;
        io.AddMouseSourceEvent(input.device == PointerEvent::Device::Touch ? ImGuiMouseSource_TouchScreen : ImGuiMouseSource_Mouse);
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

        pointer.apply(input);
    }

    if (trickle.focusLost) {
        pointer.clear();
    }

    pointer.advance(seconds);
}

// Moving on presses tab, as a physical keyboard would, while the editor of the field applies a submit, cancel or dismiss itself. A return key labelled `next` moves on too.
void Backend::handleTextAction(const TextEvent& event) {
    const ImGuiID field = textSession->getActiveField();
    if (field == 0 || event.edit.field != field) {
        return;
    }

    const platform::TextInput::Action action = event.action;
    const bool next = action == platform::TextInput::Action::Next || (action == platform::TextInput::Action::Submit && textSession->getOptions().returnKey == platform::TextInput::ReturnKey::Next);
    if (!next) {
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

    // The two lists trade places, so the areas of every frame reuse the storage of the frame before the last one.
    std::swap(blockedPrevious, blocked);
    blocked.clear();
    touchControls.clear();
    requestedCursor.reset();
    frameTextures.clear();
    player.beginFrame();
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
    findPointerOwner();
    ImGui::ErrorRecoveryStoreState(&recovery->state);
    frameActive = true;
}

// The areas of the last frame tell which GUI the pointer is over now, since the GUIs share one window, where an item or a child window of a GUI drawn first would otherwise keep the pointer from the GUIs drawn over it. A press stays with the GUI that holds it, and a press of no GUI, such as on empty space, leaves the pointer to ImGui, as does a window above the GUIs, such as a window component.
void Backend::findPointerOwner() {
    std::swap(pointerAreasPrevious, pointerAreas);
    pointerAreas.clear();
    pressingGuiPrevious = std::exchange(pressingGui, nullptr);
    pointerOwner.reset();

    const ImGuiContext& state = *imguiContext;
    if (state.HoveredWindow == nullptr || state.HoveredWindow->RootWindow->ID != transparentWindow) {
        return;
    }

    const void* holder = state.ActiveId != 0 ? pressingGuiPrevious : nullptr;
    if (state.ActiveId != 0 && holder == nullptr) {
        return;
    }

    const std::optional<math::Vec2> place = pointer.getPosition();
    for (const PointerArea& candidate : pointerAreasPrevious | std::views::reverse) {
        if (holder != nullptr && candidate.gui != holder) {
            continue;
        }

        if (place && candidate.area.contains(*place)) {
            pointerOwner = candidate;
            return;
        }
    }

    // A press that left the areas of its GUI hovers nothing, so its release clicks nothing.
    if (holder != nullptr) {
        pointerOwner = PointerArea{.gui = holder};
    }
}

void Backend::beginGuiPointer(const void* gui) {
    drawingGui = gui;
    ImGuiContext& state = *imguiContext;
    aliveBefore = state.ActiveIdIsAlive;
    if (!pointerOwner) {
        return;
    }

    hoveredWindow = state.HoveredWindow;
    state.HoveredWindow = gui == pointerOwner->gui ? ImGui::FindWindowByID(pointerOwner->window) : nullptr;
}

void Backend::endGuiPointer() {
    ImGuiContext& state = *imguiContext;
    if (aliveBefore == 0 && state.ActiveIdIsAlive != 0 && pressingGui == nullptr) {
        pressingGui = drawingGui;
    }

    if (pointerOwner) {
        state.HoveredWindow = hoveredWindow;
    }

    drawingGui = nullptr;
}

// The press that an item of a layer starts belongs to the layer, which keeps it, and the GUI around the layer takes the pointer back where it was once the layer ends.
void Backend::beginPointerLayer(const void* layer) {
    ImGuiContext& state = *imguiContext;
    PointerLayer& saved = pointerLayers.emplace_back(PointerLayer{.outer = drawingGui, .hovered = state.HoveredWindow, .aliveBefore = aliveBefore, .active = drawingGui != nullptr});
    if (!saved.active) {
        return;
    }

    drawingGui = layer;
    aliveBefore = state.ActiveIdIsAlive;
    if (pointerOwner) {
        state.HoveredWindow = layer == pointerOwner->gui ? ImGui::FindWindowByID(pointerOwner->window) : nullptr;
    }
}

void Backend::endPointerLayer() {
    if (pointerLayers.empty()) {
        return;
    }

    const PointerLayer saved = pointerLayers.back();
    pointerLayers.pop_back();
    if (!saved.active) {
        return;
    }

    ImGuiContext& state = *imguiContext;
    if (aliveBefore == 0 && state.ActiveIdIsAlive != 0 && pressingGui == nullptr) {
        pressingGui = drawingGui;
    }

    state.HoveredWindow = saved.hovered;
    drawingGui = saved.outer;
    aliveBefore = saved.aliveBefore;
}

void Backend::takePointer(const math::Rect& area) {
    addPointerArea(area, ImGui::GetCurrentWindow()->ID, false);
}

void Backend::takePlayPointer(const math::Rect& area) {
    addPointerArea(area, ImGui::GetCurrentWindow()->ID, true);
}

// Only the GUIs of the window of app GUIs share their window, and an area counts where its window shows it.
void Backend::addPointerArea(const math::Rect& area, ImGuiID owner, bool play) {
    const ImGuiWindow& current = *ImGui::GetCurrentWindow();
    if (drawingGui == nullptr || current.RootWindow->ID != transparentWindow) {
        return;
    }

    const math::Rect clip = math::Rect::fromMinMax({current.ClipRect.Min.x, current.ClipRect.Min.y}, {current.ClipRect.Max.x, current.ClipRect.Max.y});
    const math::Rect shown = area.intersection(clip);
    if (shown.isEmpty()) {
        return;
    }

    pointerAreas.push_back({.area = shown, .gui = drawingGui, .window = owner, .play = play});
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

math::Rect Backend::getDisplayRect() const noexcept {
    const ImGuiIO& io = imguiContext->IO;
    return {0.0F, 0.0F, io.DisplaySize.x, io.DisplaySize.y};
}

void Backend::setTransparentWindow() {
    transparentWindow = ImGui::GetCurrentWindow()->ID;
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

// A finger that travels past the slop, that shares the screen or that drags an area, such as one that caught gliding content, is a swipe, a drag or a pinch, never a tap, so the item it pressed lets it go unless the item follows it, the way a touch screen tells taps from gestures. A field being edited keeps editing while the finger scrolls the area around it.
void Backend::releaseTravelledTouch() {
    if (!primaryTouch || imguiContext->ActiveId == 0 || isFollowingTouch()) {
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

void Backend::blockPointer(const math::Rect& area) {
    blocked.push_back(area);
    takePointer(area);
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

bool Backend::isUsingPointer() const {
    const ImGuiContext& state = *imguiContext;
    if (!state.IO.WantCaptureMouse || pointer.isTouch()) {
        return false;
    }

    if (state.HoveredWindow == nullptr || state.HoveredWindow->ID != transparentWindow) {
        return true;
    }

    // Over the transparent GUI window only the ImGui items and the areas that components took or blocked in the last frame keep the pointer from the app, unless the last area under the pointer is a play area. A press on empty space makes ImGui hold the move id of that window, which is no item.
    const std::optional<math::Vec2> place = pointer.getPosition();
    const auto covers = [&place](const math::Rect& area) { return place && area.contains(*place); };
    const auto reversed = pointerAreasPrevious | std::views::reverse;
    const auto taken = std::ranges::find_if(reversed, covers, &PointerArea::area);
    const bool activeItem = state.ActiveId != 0 && state.ActiveId != state.HoveredWindow->MoveId;
    return state.HoveredIdPreviousFrame != 0 || (taken != reversed.end() && !taken->play) || activeItem || std::ranges::any_of(blockedPrevious, covers);
}

// The router asks between frames of ImGui, where the windows that are active and the areas that the components took are those of the last frame, which is what the person saw.
bool Backend::coversPoint(math::Vec2 point) const {
    const ImGuiWindow* hovered = findWindowAt(point);
    if (hovered == nullptr) {
        return imguiContext->OpenPopupStack.Size > 0;
    }

    if (hovered->ID != transparentWindow) {
        return true;
    }

    const auto covers = [point](const math::Rect& area) { return area.contains(point); };
    return std::ranges::any_of(pointerAreas, covers, &PointerArea::area) || std::ranges::any_of(blocked, covers);
}

// The areas over the window of app GUIs lie in the order they were drawn, so the last one under the point is what the person saw there.
bool Backend::isInterfaceAt(math::Vec2 point) const {
    const ImGuiWindow* hovered = findWindowAt(point);
    if (hovered == nullptr || hovered->ID != transparentWindow) {
        return coversPoint(point);
    }

    const auto reversed = pointerAreas | std::views::reverse;
    const auto last = std::ranges::find_if(reversed, [point](const PointerArea& area) { return area.area.contains(point); });
    if (last != reversed.end()) {
        return !last->play;
    }

    return std::ranges::any_of(blocked, [point](const math::Rect& area) { return area.contains(point); });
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

// The windows lie in the order ImGui shows them, from the back, and a window that takes no mouse input, such as the one of the GUIs under a presentation, lets the pointer through.
const ImGuiWindow* Backend::findWindowAt(math::Vec2 point) const {
    const ImVec2 place{point.x, point.y};
    for (int index = imguiContext->Windows.Size - 1; index >= 0; --index) {
        const ImGuiWindow* candidate = imguiContext->Windows[index];
        const bool shown = candidate->Active && !candidate->Hidden && (candidate->Flags & ImGuiWindowFlags_NoMouseInputs) == 0;
        if (shown && candidate->OuterRectClipped.Contains(place)) {
            return candidate;
        }
    }

    return nullptr;
}

bool Backend::isUsingKeyboard() const {
    return imguiContext->IO.WantCaptureKeyboard;
}

// The segment keeps the clip that its command takes, which tools read back with `inspect`.
void Backend::addSegment(const DrawListPlayer::Segment& segment) {
    ImDrawList& list = *ImGui::GetWindowDrawList();
    DrawListPlayer::Segment placed = segment;
    const ImVec4 clip = list._CmdHeader.ClipRect;
    placed.placeClip = math::Rect::fromMinMax({clip.x, clip.y}, {clip.z, clip.w});
    SegmentCall call{.owner = this, .index = player.add(placed)};
    list.AddCallback(&runSegment, &call, sizeof(call));
}

bool Backend::beginChild(const char* id, math::Vec2 size, ImGuiChildFlags childFlags, ImGuiWindowFlags windowFlags) {
    const ImGuiWindowFlags inputs = inertDepth > 0 ? ImGuiWindowFlags_NoMouseInputs : ImGuiWindowFlags_None;
    const bool visible = ImGui::BeginChild(id, {size.x, size.y}, childFlags, windowFlags | inputs);
    const ImGuiWindow& child = *ImGui::GetCurrentWindow();
    if (inertDepth == 0) {
        addPointerArea(math::Rect::fromMinMax({child.Pos.x, child.Pos.y}, {child.Pos.x + child.Size.x, child.Pos.y + child.Size.y}), child.ID, false);
    }
    ChildCall call{.owner = this, .window = &child};
    child.ParentWindow->DrawList->AddCallback(&runChildCall, &call, sizeof(call));
    return visible;
}

void Backend::beginInert() {
    ImGui::PushItemFlag(ImGuiItemFlags_Disabled, true);
    ++inertDepth;
}

void Backend::endInert() {
    --inertDepth;
    ImGui::PopItemFlag();
}

void Backend::pushFade(const Fade& fade) {
    fades.push_back(fade);
    FadeCall call{.owner = this, .index = fades.size() - 1};
    ImGui::GetWindowDrawList()->AddCallback(&runPushFade, &call, sizeof(call));
}

void Backend::popFade() {
    FadeCall call{.owner = this};
    ImGui::GetWindowDrawList()->AddCallback(&runPopFade, &call, sizeof(call));
}

std::size_t Backend::pushEffect(std::shared_ptr<const NodeEffect> effect) {
    const bool grouped = effect->grouped;
    effects.push_back(std::move(effect));
    EffectCall call{.owner = this, .index = effects.size() - 1};
    if (grouped) {
        ImGui::GetWindowDrawList()->AddCallback(&runPushGroup, &call, sizeof(call));
    }

    return call.index;
}

void Backend::popEffect(std::size_t index) {
    EffectCall call{.owner = this, .index = index};
    if (effects[index]->grouped) {
        ImGui::GetWindowDrawList()->AddCallback(&runPopGroup, &call, sizeof(call));
    }
}

void Backend::pushEffectClip(std::size_t index) {
    EffectCall call{.owner = this, .index = index};
    ImGui::GetWindowDrawList()->AddCallback(&runPushEffectClip, &call, sizeof(call));
}

void Backend::popEffectClip(std::size_t index) {
    EffectCall call{.owner = this, .index = index};
    ImGui::GetWindowDrawList()->AddCallback(&runPopEffectClip, &call, sizeof(call));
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

    ImDrawData& data = *ImGui::GetDrawData();
    updateTextures(data);

    // Text fields of the UI edit through the text session, while other ImGui text inputs, such as those of `haylen.imgui`, type through the plain keyboard that it holds for them.
    textSession->publish(imguiContext->PlatformImeData.WantTextInput);

    const ImGuiMouseCursor imguiCursor = isUsingPointer() ? ImGui::GetMouseCursor() : ImGuiMouseCursor_Arrow;
    const platform::Window::Cursor wanted = requestedCursor ? *requestedCursor : toCursor(imguiCursor);
    if (wanted != cursor) {
        cursor = wanted;
        window.setCursor(wanted);
    }

    drawLists(renderer, std::span<const ImDrawList* const>(data.CmdLists.Data, static_cast<std::size_t>(data.CmdLists.Size)));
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

// The deferred windows draw in the order of the draw data of the frame, so they cover each other as they would have in it.
void Backend::renderDeferred(graphics2d::Renderer2D& renderer, const void* group) {
    const auto inGroup = [group](const DeferredList& deferred) { return deferred.group == group; };
    if (std::ranges::none_of(deferredLists, inGroup)) {
        return;
    }

    makeCurrent();
    drawnLists.clear();
    const ImDrawData& data = *ImGui::GetDrawData();
    for (const ImDrawList* list : std::span<ImDrawList* const>(data.CmdLists.Data, static_cast<std::size_t>(data.CmdLists.Size))) {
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
    const bool empty = std::ranges::all_of(lists, [](const ImDrawList* list) { return list->VtxBuffer.Size == 0; });
    if (empty && player.getSegments().empty()) {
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

void Backend::drawWindow(const ImGuiWindow& imguiWindow) {
    if (!imguiWindow.Active || imguiWindow.Hidden) {
        return;
    }

    drawList(*imguiWindow.DrawList);

    for (const ImGuiWindow* child : imguiWindow.DC.ChildWindows) {
        drawWindow(*child);
    }
}

// A list draws once a frame, so a child window drawn inside its parent, or a window drawn before the frame ends, is left out when the lists of ImGui reach it, and a deferred list waits for `renderDeferred`.
void Backend::drawList(const ImDrawList& list) {
    const bool deferred = std::ranges::find(deferredLists, &list, &DeferredList::list) != deferredLists.end();
    if (deferred || std::ranges::find(renderedLists, &list) != renderedLists.end()) {
        return;
    }

    renderedLists.push_back(&list);

    for (const ImDrawCmd& command : list.CmdBuffer) {
        if (command.UserCallback != nullptr) {
            command.UserCallback(&list, &command);
            continue;
        }

        const ImTextureData* atlas = command.TexRef._TexData;
        const graphics::Texture* texture = atlas != nullptr && atlas->TexID == ImTextureID_Invalid ? nullptr : findTexture(command.GetTexID());
        const math::Rect clip = getClip(command);
        if (texture == nullptr || command.ElemCount == 0 || clip.isEmpty()) {
            continue;
        }

        // Only the vertices this command uses are copied, so each mesh uploads exactly what it draws.
        const std::span<const ImDrawIdx> used(list.IdxBuffer.Data + command.IdxOffset, command.ElemCount);
        const auto [lowest, highest] = std::ranges::minmax(used);
        const std::size_t first = command.VtxOffset + lowest;
        meshVertices.clear();
        for (std::size_t index = first; index <= command.VtxOffset + highest; ++index) {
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
