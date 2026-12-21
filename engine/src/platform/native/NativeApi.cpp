#include "haylen/platform/native/NativeApi.hpp"

#include <algorithm>
#include <span>
#include <utility>

#include "haylen/core/Log.hpp"

namespace haylen::platform {

NativeApi::NativeApi(const HaylenNativeApi& entries) noexcept : table(entries) {}

// The handler runs outside the lock, so it may register handlers or answer at once.
bool NativeApi::dispatch(std::uint64_t call, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers) {
    const std::optional<Handler> found = find(method);
    if (!found) {
        return false;
    }

    std::vector<HaylenNativeBuffer> views;
    views.reserve(buffers.size());
    for (const std::vector<std::byte>& buffer : buffers) {
        views.push_back({.data = buffer.data(), .size = buffer.size()});
    }

    found->handler(found->user, call, std::string(method).c_str(), std::string(paramsJson).c_str(), views.data(), views.size());
    return true;
}

bool NativeApi::cancel(std::uint64_t call, std::string_view method) {
    const std::optional<Handler> found = find(method);
    if (!found) {
        return false;
    }

    if (found->cancel != nullptr) {
        found->cancel(found->user, call);
    }

    return true;
}

std::optional<NativeApi::Handler> NativeApi::find(std::string_view method) {
    const std::scoped_lock lock(mutex);
    const auto found = handlers.find(std::string(method));
    if (found == handlers.end()) {
        return std::nullopt;
    }

    return found->second;
}

// The opener runs outside the lock, so it may register screens or end the screen at once.
bool NativeApi::openScreen(const ScreenRequest& request) {
    const std::optional<ScreenHandler> found = findScreen(request.plugin, request.screen);
    if (!found) {
        return false;
    }

    std::vector<HaylenNativeBuffer> views;
    views.reserve(request.params.buffers.size());
    for (const std::vector<std::byte>& buffer : request.params.buffers) {
        views.push_back({.data = buffer.data(), .size = buffer.size()});
    }

    found->open(found->user, request.id, request.params.json.dump().c_str(), views.data(), views.size());
    return true;
}

bool NativeApi::cancelScreen(std::string_view plugin, std::string_view name, std::uint64_t screen) {
    const std::optional<ScreenHandler> found = findScreen(plugin, name);
    if (!found) {
        return false;
    }

    if (found->cancel != nullptr) {
        found->cancel(found->user, screen);
    }

    return true;
}

std::optional<NativeApi::ScreenHandler> NativeApi::findScreen(std::string_view plugin, std::string_view name) {
    const std::scoped_lock lock(mutex);
    const auto found = screens.find(getScreenKey(plugin, name));
    if (found == screens.end()) {
        return std::nullopt;
    }

    return found->second;
}

std::string NativeApi::getScreenKey(std::string_view plugin, std::string_view name) {
    return std::string(plugin) + "." + std::string(name);
}

bool NativeApi::isAppCovered() {
    const std::scoped_lock lock(mutex);
    return covers > 0;
}

void NativeApi::setWindow(const HaylenNativeWindow& value) {
    const std::scoped_lock lock(mutex);
    if (value.handle == nullptr) {
        window.reset();
        return;
    }

    window = value;
}

std::vector<std::string> NativeApi::getPlugins() {
    const std::scoped_lock lock(mutex);
    return {plugins.begin(), plugins.end()};
}

// The handlers run outside the lock, so they may register more handlers or send events.
void NativeApi::reportError(const core::Json& report) {
    std::vector<ErrorHandler> snapshot;
    {
        const std::scoped_lock lock(mutex);
        snapshot = errorHandlers;
    }

    if (snapshot.empty()) {
        return;
    }

    const std::string text = report.dump(-1, ' ', false, core::Json::error_handler_t::replace);
    for (const ErrorHandler& entry : snapshot) {
        entry.handler(entry.user, text.c_str());
    }
}

std::optional<HaylenNativeWindow> NativeApi::findWindow() {
    const std::scoped_lock lock(mutex);
    return window;
}

void NativeApi::addHandler(std::string_view method, HaylenNativeHandler handler, HaylenNativeCancel canceller, void* user) {
    if (method.empty()) {
        core::Log::error("A native library registered a handler without a method name.");
        return;
    }

    const std::scoped_lock lock(mutex);
    if (handler == nullptr) {
        handlers.erase(std::string(method));
        return;
    }

    handlers.insert_or_assign(std::string(method), Handler{.handler = handler, .cancel = canceller, .user = user});
}

void NativeApi::addScreen(std::string_view plugin, std::string_view name, HaylenNativeScreenOpener open, HaylenNativeScreenCancel canceller, void* user) {
    if (plugin.empty() || name.empty()) {
        core::Log::error("A native library registered a screen without its plugin or its name.");
        return;
    }

    const std::scoped_lock lock(mutex);
    if (open == nullptr) {
        screens.erase(getScreenKey(plugin, name));
        return;
    }

    screens.insert_or_assign(getScreenKey(plugin, name), ScreenHandler{.open = open, .cancel = canceller, .user = user});
}

void NativeApi::addPlugin(std::string_view id) {
    if (id.empty()) {
        core::Log::error("A native library declared the native part of a plugin without its id.");
        return;
    }

    const std::scoped_lock lock(mutex);
    plugins.emplace(id);
}

void NativeApi::addErrorHandler(HaylenNativeErrorHandler handler, void* user) {
    if (handler == nullptr) {
        core::Log::error("A native library registered an error handler without a function.");
        return;
    }

    const ErrorHandler entry{.handler = handler, .user = user};
    const std::scoped_lock lock(mutex);
    if (std::ranges::find(errorHandlers, entry) == errorHandlers.end()) {
        errorHandlers.push_back(entry);
    }
}

void NativeApi::cover() {
    const std::scoped_lock lock(mutex);
    ++covers;
}

void NativeApi::uncover() {
    {
        const std::scoped_lock lock(mutex);
        if (covers > 0) {
            --covers;
            return;
        }
    }

    core::Log::error("A native library uncovered the app without covering it first.");
}

void NativeApi::retainCallback(std::shared_ptr<NativeCallback> callback) {
    const NativeCallback* key = callback.get();
    const std::scoped_lock lock(mutex);
    callbacks.insert_or_assign(key, std::move(callback));
}

void NativeApi::releaseCallback(const NativeCallback& callback) {
    const std::scoped_lock lock(mutex);
    callbacks.erase(&callback);
}

} // namespace haylen::platform
