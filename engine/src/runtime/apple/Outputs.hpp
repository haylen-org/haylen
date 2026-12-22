#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#import <UIKit/UIKit.h>

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/gpu/Surface.hpp"
#include "platform/OutputReport.hpp"
#import "runtime/apple/Displays.hpp"
#import "runtime/apple/NativeViews.hpp"

@class HaylenOutputView;

namespace haylen::platform::apple {

// The outputs of the app on the external displays of an iPhone or an iPad, each a window in the scene that UIKit connects for its display, with a Metal layer that the GPU device draws into. A display without such a scene, such as one that Stage Manager extends the windows of the iPad to, shows no output. Everything runs on the main thread, which is the frame thread.
class Outputs final {
  public:
    // Finds the scenes of the displays by the ids that the displays of the device give them, and lays the native views of the GUIs on each output over the view of its window.
    Outputs(std::shared_ptr<Displays> value, std::shared_ptr<NativeViews> views) : displays(std::move(value)), nativeViews(std::move(views)) {}

    // Opens a window in the scene of the display, whose surface takes the samples and the vertical sync of the template, and returns the sentence that says why it cannot, or an empty text.
    [[nodiscard]] std::string open(std::uint32_t number, std::string_view display, const gpu::Surface& surface);
    void close(std::uint32_t number);
    [[nodiscard]] OutputReport getReport(std::uint32_t number);

    // Takes the new size of the view of an output.
    void resize(std::uint32_t number);

    // Ends the outputs in a scene that disconnected, whose display went away.
    void disconnect(UIScene* scene);

    // Shows black in the window of the scene of an external display, which shows no output.
    static void clear(UIWindow* window);

    // Registers on the view controller of the window of the app, or unregisters, the scene accessory through which iOS 27 and later connect the scene of an external display to an app, which earlier releases connect on their own. An external display shows the scene of the app while the accessory is registered, and a mirror of its window otherwise.
    void setAccessory(bool value);

  private:
    struct Entry {
        UIWindowScene* scene = nil;
        UIWindow* window = nil;
        HaylenOutputView* view = nil;
        OutputReport report;
    };

    static void announce(std::uint32_t number);

    std::shared_ptr<Displays> displays;
    std::shared_ptr<NativeViews> nativeViews;
    std::map<std::uint32_t, Entry> entries;
    NSObject* accessory = nil;
    UIViewController* accessoryController = nil;
};

} // namespace haylen::platform::apple
#endif
