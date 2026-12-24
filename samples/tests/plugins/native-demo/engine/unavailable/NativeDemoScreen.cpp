#include "NativeDemoScreen.hpp"

namespace native_demo_plugin {

// The native part of the plugin in the language of the platform opens the screens on the systems without the desktop half.
struct NativeDemoScreen::Showing {};

NativeDemoScreen::NativeDemoScreen() = default;

NativeDemoScreen::~NativeDemoScreen() = default;

void NativeDemoScreen::close() {}

} // namespace native_demo_plugin
