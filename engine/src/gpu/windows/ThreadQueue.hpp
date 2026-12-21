#pragma once

#include <windows.h>

#include <DispatcherQueue.h>
#include <wrl/client.h>

#include <string>

namespace haylen::gpu {

// The dispatcher queue of the thread that runs the messages of the windows, which the events of the Windows Runtime about a window, such as the changes of the advanced color of its monitor, reach. The thread joins the Windows Runtime as a single-threaded apartment, or keeps the apartment it already joined, and one queue serves the thread until it stops, so the owner of the windows of the thread holds it for as long as the thread runs.
class ThreadQueue final {
  public:
    ThreadQueue();
    ThreadQueue(const ThreadQueue&) = delete;
    ThreadQueue& operator=(const ThreadQueue&) = delete;
    ~ThreadQueue();

    // The sentence that says why the thread has no queue, or an empty text where it has one.
    [[nodiscard]] const std::string& getMissing() const noexcept {
        return missing;
    }

  private:
    bool joined = false;
    Microsoft::WRL::ComPtr<ABI::Windows::System::IDispatcherQueueController> controller;
    std::string missing;
};

} // namespace haylen::gpu
