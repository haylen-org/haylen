#include "gpu/windows/ThreadQueue.hpp"

#include <roapi.h>
#include <windows.foundation.h>
#include <windows.system.h>

namespace haylen::gpu {

ThreadQueue::ThreadQueue() {
    const HRESULT apartment = RoInitialize(RO_INIT_SINGLETHREADED);
    joined = SUCCEEDED(apartment);
    if (!joined && apartment != RPC_E_CHANGED_MODE) {
        missing = "Windows lets the thread of the window reach no part of the Windows Runtime.";
        return;
    }

    const DispatcherQueueOptions options{.dwSize = sizeof(DispatcherQueueOptions), .threadType = DQTYPE_THREAD_CURRENT, .apartmentType = DQTAT_COM_NONE};
    if (FAILED(CreateDispatcherQueueController(options, &controller))) {
        missing = "Windows gave the thread of the window no dispatcher queue.";
    }
}

// The queue stops before the thread leaves the Windows Runtime, which the thread joined for it.
ThreadQueue::~ThreadQueue() {
    if (controller != nullptr) {
        Microsoft::WRL::ComPtr<ABI::Windows::Foundation::IAsyncAction> shutdown;
        controller->ShutdownQueueAsync(&shutdown);
        controller.Reset();
    }

    if (joined) {
        RoUninitialize();
    }
}

} // namespace haylen::gpu
