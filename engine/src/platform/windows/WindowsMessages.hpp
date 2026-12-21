#pragma once

#include <windows.h>

#include <vector>

namespace haylen::platform {

// A hidden top-level window of the process that hears the messages that Windows sends to every top-level window, such as `WM_SETTINGCHANGE`, `WM_SYSCOLORCHANGE`, `WM_POWERBROADCAST` and `WM_TIMECHANGE`, and hands each one to its listeners on the thread that runs the messages of the app. The observers of the system share it, so they follow the system from the launch of the process instead of from the window of the app. The window exists while it has a listener.
class WindowsMessages final {
  public:
    class Listener {
      public:
        Listener() = default;
        Listener(const Listener&) = delete;
        Listener& operator=(const Listener&) = delete;
        virtual ~Listener() = default;

        virtual void receive(UINT message, WPARAM wParam, LPARAM lParam) = 0;
    };

    WindowsMessages() = default;
    WindowsMessages(const WindowsMessages&) = delete;
    WindowsMessages& operator=(const WindowsMessages&) = delete;
    ~WindowsMessages();

    // Opens the window for the first listener and throws `std::runtime_error` when Windows refuses it.
    void add(Listener& listener);
    // Closes the window once its last listener leaves.
    void remove(Listener& listener);

    [[nodiscard]] HWND getWindow() const noexcept {
        return window;
    }

  private:
    static constexpr const wchar_t* kClassName = L"HaylenSystemMessages";

    void open();
    void close() noexcept;
    static LRESULT CALLBACK windowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    HWND window = nullptr;
    std::vector<Listener*> listeners;
    // The listeners that hear a message, so a listener that leaves while another hears it never shifts the list under the loop.
    std::vector<Listener*> heard;
};

} // namespace haylen::platform
