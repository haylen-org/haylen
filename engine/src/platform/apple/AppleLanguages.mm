#import "platform/apple/AppleLanguages.hpp"

#import <Foundation/Foundation.h>

#include <string>
#include <vector>

#include "platform/Process.hpp"

namespace haylen::platform {

void AppleLanguages::observe() {
    notifications.add(NSNotificationCenter.defaultCenter, NSCurrentLocaleDidChangeNotification, &AppleLanguages::report);
    report();
}

void AppleLanguages::stop() {
    notifications.removeAll();
}

void AppleLanguages::report() {
    std::vector<std::string> languages;
    for (NSString* language in NSLocale.preferredLanguages) {
        languages.emplace_back(language.UTF8String);
    }

    Process::getCurrent().getSystemState().reportLanguages(languages);
}

} // namespace haylen::platform
