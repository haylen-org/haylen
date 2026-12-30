#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#import <UIKit/UIKit.h>

#include <vector>

#include "haylen/math/Rect2D.hpp"

namespace haylen::platform::apple {

// The cutouts of the screen over the window of an iPhone, such as the dynamic island or the camera of the foldable iPhone, which UIKit reports from iOS 27.1 as the regions of a view that elements of the screen occlude. The view controller of the window reads them again before every layout of its view, and a turn of the screen asks for one, on the main thread, which is the frame thread of SDL.
class Cutouts final {
  public:
    void refresh(UIView* view);
    void get(std::vector<math::Rect2D>& cutouts) const;

  private:
    std::vector<math::Rect2D> regions;
};

} // namespace haylen::platform::apple
#endif
