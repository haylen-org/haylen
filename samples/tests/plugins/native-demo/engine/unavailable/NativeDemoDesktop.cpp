#include "NativeDemoDesktop.hpp"

namespace native_demo {

NativeDemoDesktop::NativeDemoDesktop(NativeDemoServices& contract) : services(contract) {}

// The native part of the plugin in the language of the platform answers every method and screen on the systems without the desktop half, so the half adds nothing there.
HaylenResult NativeDemoDesktop::start(HaylenError*) {
    return HAYLEN_RESULT_OK;
}

} // namespace native_demo
