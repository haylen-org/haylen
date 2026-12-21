#pragma once

#import <Foundation/Foundation.h>

#include <functional>
#include <vector>

namespace haylen::platform::apple {

// The notifications that one observer of the system hears on the main queue, each through the boundary guard with its name, until the observer removes them.
class Notifications final {
  public:
    void add(NSNotificationCenter* center, NSNotificationName name, std::function<void()> heard);
    void removeAll();

  private:
    struct Entry {
        NSNotificationCenter* center = nil;
        id<NSObject> token = nil;
    };

    std::vector<Entry> entries;
};

} // namespace haylen::platform::apple
