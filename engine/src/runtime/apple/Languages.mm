#import "runtime/apple/Languages.hpp"

#import <Foundation/Foundation.h>

#include <string>
#include <vector>

#include "runtime/Process.hpp"

namespace haylen::platform::apple {

void Languages::observe() {
    notifications.add(NSNotificationCenter.defaultCenter, NSCurrentLocaleDidChangeNotification, &Languages::report);
    report();
}

void Languages::stop() {
    notifications.removeAll();
}

void Languages::report() {
    std::vector<std::string> languages;
    for (NSString* language in NSLocale.preferredLanguages) {
        languages.emplace_back(language.UTF8String);
    }

    Process::getCurrent().getSystemState().reportLanguages(languages);
}

} // namespace haylen::platform::apple
