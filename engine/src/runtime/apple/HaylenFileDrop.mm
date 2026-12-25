#import "runtime/apple/HaylenFileDrop.h"

#if !TARGET_OS_OSX && !TARGET_OS_TV
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Log.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "platform/SystemStateService.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Process.hpp"

using haylen::platform::BoundaryGuard;
using haylen::platform::NativeWindow;
using haylen::platform::Process;

@implementation HaylenFileDrop

- (void)attachToView:(UIView*)view {
    [view addInteraction:[[UIDropInteraction alloc] initWithDelegate:self]];
}

// The type in which the item hands over its file, the first one that it offers, or nil for an item that is no file: a link, a folder, and a text that the person selected, which has no name.
+ (NSString*)fileTypeOf:(NSItemProvider*)provider {
    NSString* first = provider.registeredTypeIdentifiers.firstObject;
    if (first == nil) {
        return nil;
    }

    UTType* offered = [UTType typeWithIdentifier:first];
    const BOOL isLink = [offered conformsToType:UTTypeURL] && ![offered conformsToType:UTTypeFileURL];
    const BOOL isSelection = provider.suggestedName == nil && [provider canLoadObjectOfClass:NSString.class];
    if (isLink || isSelection) {
        return nil;
    }

    for (NSString* identifier in provider.registeredTypeIdentifiers) {
        UTType* type = [UTType typeWithIdentifier:identifier];
        if ([type conformsToType:UTTypeData] && ![type conformsToType:UTTypeURL]) {
            return identifier;
        }
    }

    return nil;
}

// Moves the file that UIKit deletes once this returns into a folder of its own, where it keeps its name, and returns its path, or an empty one with the reason in the log.
+ (std::string)takeFile:(NSURL*)file error:(NSError*)failure {
    if (file == nil) {
        haylen::core::Log::error("The app could not read a file that fell on its window: {}", failure != nil ? failure.localizedDescription.UTF8String : "The system gave no reason.");
        return {};
    }

    NSURL* folder = [[NSFileManager.defaultManager.temporaryDirectory URLByAppendingPathComponent:@"dropped" isDirectory:YES] URLByAppendingPathComponent:NSUUID.UUID.UUIDString isDirectory:YES];
    NSURL* copy = [folder URLByAppendingPathComponent:file.lastPathComponent isDirectory:NO];
    NSError* error = nil;
    const BOOL taken = [NSFileManager.defaultManager createDirectoryAtURL:folder withIntermediateDirectories:YES attributes:nil error:&error] && [NSFileManager.defaultManager moveItemAtURL:file toURL:copy error:&error];
    if (!taken) {
        haylen::core::Log::error("The app could not keep the file \"{}\" that fell on its window: {}", file.lastPathComponent.UTF8String, error.localizedDescription.UTF8String);
        return {};
    }

    return copy.fileSystemRepresentation;
}

// The files that the app could not read left an empty path, and a drop without any other reaches nothing.
+ (void)report:(std::vector<std::string>)paths position:(haylen::math::Vec2)position {
    std::erase(paths, std::string{});
    if (!paths.empty()) {
        Process::getCurrent().getSystemState().reportFileDrop({.paths = std::move(paths), .position = position});
    }
}

- (BOOL)dropInteraction:(UIDropInteraction*)interaction canHandleSession:(id<UIDropSession>)session {
    for (UIDragItem* item in session.items) {
        if ([HaylenFileDrop fileTypeOf:item.itemProvider] != nil) {
            return YES;
        }
    }

    return NO;
}

- (UIDropProposal*)dropInteraction:(UIDropInteraction*)interaction sessionDidUpdate:(id<UIDropSession>)session {
    return [[UIDropProposal alloc] initWithDropOperation:UIDropOperationCopy];
}

// Every file loads on a queue of UIKit into its own place of the list, which keeps the order of the drag, and the app hears of the drop once the last one arrived.
- (void)dropInteraction:(UIDropInteraction*)interaction performDrop:(id<UIDropSession>)session {
    const CGPoint point = [session locationInView:interaction.view];
    const float scale = NativeWindow::getScale();
    const haylen::math::Vec2 position{static_cast<float>(point.x) * scale, static_cast<float>(point.y) * scale};
    const auto paths = std::make_shared<std::vector<std::string>>(session.items.count);
    dispatch_group_t loading = dispatch_group_create();
    std::size_t index = 0;

    for (UIDragItem* item in session.items) {
        NSString* type = [HaylenFileDrop fileTypeOf:item.itemProvider];
        const std::size_t place = index++;
        if (type == nil) {
            continue;
        }

        dispatch_group_enter(loading);
        // clang-format off
        [item.itemProvider loadFileRepresentationForTypeIdentifier:type completionHandler:^(NSURL* file, NSError* error) {
            BoundaryGuard::run("the file of a drop", [&] { paths->at(place) = [HaylenFileDrop takeFile:file error:error]; });
            dispatch_group_leave(loading);
        }];
        // clang-format on
    }

    // clang-format off
    dispatch_group_notify(loading, dispatch_get_main_queue(), ^{
        BoundaryGuard::run("the end of a drop", [&] { [HaylenFileDrop report:std::move(*paths) position:position]; });
    });
    // clang-format on
}

@end
#endif
