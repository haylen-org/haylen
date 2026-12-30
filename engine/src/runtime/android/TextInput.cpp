#include "runtime/android/TextInput.hpp"

#include <cmath>
#include <string_view>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/platform/Event.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "runtime/android/Activity.hpp"
#include "runtime/android/Runtime.hpp"

namespace haylen::platform::android {

TextInput::TextInput(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass textInput = jni->findClass("dev/haylen/HaylenTextInput");
    editMethod = jni->findMethod(textInput, "edit", "([B)V");
    finishMethod = jni->findMethod(textInput, "finish", "()V");
    setVisibleFieldsMethod = jni->findMethod(textInput, "setVisibleFields", "([B)V");
    submitFormMethod = jni->findMethod(textInput, "submitForm", "()V");
    showEditMenuMethod = jni->findMethod(textInput, "showEditMenu", "([B)V");
    hideEditMenuMethod = jni->findMethod(textInput, "hideEditMenu", "()V");
}

bool TextInput::isOpenedAtEnd() const noexcept {
    return Process::getCurrent().getCapabilities().get<Activity>().isTelevision();
}

void TextInput::edit(const Field& value) {
    callWithText(editMethod, toJson(value).dump(-1, ' ', false, core::Json::error_handler_t::replace));
    edited = value.id;
}

void TextInput::finish() {
    jni->call(finishMethod);
    edited = kKeyboardField;
}

// Only the autofill service of the system reads the fields on the screen, since Android opens the keyboard outside a tap of the person as well.
void TextInput::setVisibleFields(std::span<const Field> fields, float) {
    core::Json list = core::Json::array();
    for (const Field& field : fields) {
        list.push_back(toJson(field));
    }

    callWithText(setVisibleFieldsMethod, list.dump(-1, ' ', false, core::Json::error_handler_t::replace));
}

// The autofill session of the activity holds every form on the screen, so the system keeps what all of them hold.
void TextInput::submitForm(std::uint64_t) {
    jni->call(submitFormMethod);
}

// The menu pastes through the hidden field that edits, so it shows only for the field that edits.
void TextInput::showEditMenu(std::uint64_t field, const math::Rect2D& target, std::span<const EditCommand> commands) {
    if (field == kKeyboardField || field != edited) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "Android shows the edit menu only for the field that edits, which the system pastes into, so the UI shows its own for this field.");
    }

    const float scale = NativeWindow::getScale();
    core::Json numbers = core::Json::array();
    for (const EditCommand command : commands) {
        numbers.push_back(static_cast<int>(command));
    }

    const core::Json menu = {{"field", field}, {"x", std::lround(target.x / scale)}, {"y", std::lround(target.y / scale)}, {"width", std::lround(target.width / scale)}, {"height", std::lround(target.height / scale)}, {"commands", std::move(numbers)}};
    callWithText(showEditMenuMethod, menu.dump());
}

void TextInput::hideEditMenu() {
    jni->call(hideEditMenuMethod);
}

void TextInput::receiveEdit(JNIEnv& env, jlong field, jlong revision, jbyteArray text, jint selectionStart, jint selectionEnd, jint compositionStart, jint compositionEnd) {
    Player::postEvent({.type = Event::Type::TextEdited, .textEdit = {.field = static_cast<std::uint64_t>(field), .revision = static_cast<std::uint64_t>(revision), .text = Jni::toString(env, text), .selectionStart = selectionStart, .selectionEnd = selectionEnd, .compositionStart = compositionStart, .compositionEnd = compositionEnd}});
}

void TextInput::receiveAction(jlong field, jint action) {
    Player::postEvent({.type = Event::Type::TextAction, .textEdit = {.field = static_cast<std::uint64_t>(field)}, .textAction = static_cast<Action>(action)});
}

// The menu offers only the commands that the engine handed it, as their numbers.
void TextInput::receiveCommand(jlong field, jint command) {
    Player::postEvent({.type = Event::Type::TextCommand, .textEdit = {.field = static_cast<std::uint64_t>(field)}, .textCommand = static_cast<EditCommand>(command)});
}

void TextInput::receiveAutofill(JNIEnv& env, jlong field, jbyteArray text) {
    Player::postEvent({.type = Event::Type::TextAutofilled, .textEdit = {.field = static_cast<std::uint64_t>(field), .text = Jni::toString(env, text)}});
}

// The window counts pixels of the screen, while the framebuffer may be smaller when the app turns high DPI off. The options travel as the numbers of their enums.
core::Json TextInput::toJson(const Field& value) {
    const float scale = NativeWindow::getScale();
    const Options& options = value.options;
    return {
        {"id", value.id}, {"revision", value.revision}, {"text", value.text}, {"selectionStart", value.selectionStart}, {"selectionEnd", value.selectionEnd}, {"selectionBackward", value.selectionBackward}, {"x", std::lround(value.bounds.x / scale)}, {"y", std::lround(value.bounds.y / scale)}, {"width", std::lround(value.bounds.width / scale)}, {"height", std::lround(value.bounds.height / scale)}, {"keyboard", static_cast<int>(options.keyboard)}, {"returnKey", static_cast<int>(options.returnKey)}, {"capitalization", static_cast<int>(options.capitalization)}, {"autocorrect", options.autocorrect}, {"maxLength", options.maxLength}, {"contentType", static_cast<int>(options.contentType)}, {"form", value.form}, {"choosing", options.choosing}, {"rowMoves", options.rowMoves},
    };
}

// The frame arrives in pixels of the window.
void TextInput::receiveKeyboard(jint x, jint y, jint width, jint height) {
    const math::Rect2D frame{static_cast<float>(x), static_cast<float>(y), static_cast<float>(width), static_cast<float>(height)};
    Process::getCurrent().getCapabilities().get<Runtime>().postWindowEvent({.type = Event::Type::KeyboardChanged, .keyboardFrame = frame});
}

void TextInput::callWithText(const Jni::Method& method, std::string_view text) {
    JNIEnv& env = jni->getEnv();
    const JavaLocalRef bytes = Jni::toBytes(env, text);
    jni->call(method, {{.l = bytes.get()}});
}

} // namespace haylen::platform::android
