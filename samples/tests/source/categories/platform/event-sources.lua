-- The events that come from the platform, and why each platform never sends some of them, as the tables of "docs/core/lifecycle.md" describe.
local sources = {}

sources.events = {
    'appActive', 'appInactive', 'appBackground', 'appLowMemory', 'appQuitRequested', 'linkOpened', 'fileOpened', 'filesDragged', 'filesDropped',
    'windowResized', 'windowFocusGained', 'windowFocusLost', 'windowFullscreenChanged', 'windowOrientationChanged', 'windowFoldChanged', 'windowSafeAreaChanged', 'windowCutoutsChanged', 'windowMoved', 'windowDisplayChanged',
    'windowAttached', 'windowDetached', 'ambientChanged',
    'displayConnected', 'displayDisconnected', 'displayChanged',
    'keyboardShown', 'keyboardHidden', 'networkOnline', 'networkOffline',
    'audioInterrupted', 'audioResumed', 'audioRouteChanged', 'audioServicesReset', 'audioUnlocked', 'interruptionBegan', 'interruptionEnded',
    'systemThemeChanged', 'accessibilitySettingsChanged', 'systemLanguagesChanged', 'batteryChanged', 'powerSavingChanged', 'thermalStateChanged', 'timeZoneChanged', 'gamepadConnected', 'gamepadDisconnected',
}

local kDesktopFold = 'A window of a desktop counts as landscape and reports no fold.'
local kNoDesktop = 'The window has no desktop.'
local kNoKeyboard = 'There is no keyboard on the screen.'
local kAlwaysFull = 'The app always fills its window.'
local kOneTv = 'The TV is the only display of the app.'
local kFloating = 'The window floats in the room, counts as landscape and has no fold and no cutout.'
local kFloatingKeyboard = 'The keyboard of visionOS floats apart from the window and covers none of it.'
local kOneWindow = 'The window is the only display of the app.'
local kFalls = 'The app hears of the files as they fall.'
local kOneScreen = 'UIKit shows a Mac Catalyst app only the screen of its window.'

sources.never = {
    macos = {
        windowOrientationChanged = kDesktopFold, windowFoldChanged = kDesktopFold, keyboardShown = kNoKeyboard, keyboardHidden = kNoKeyboard,
        audioInterrupted = 'macOS does not interrupt the audio of apps.', audioResumed = 'macOS does not interrupt the audio of apps.',
    },
    windows = {
        windowOrientationChanged = kDesktopFold, windowFoldChanged = kDesktopFold, keyboardShown = kNoKeyboard, keyboardHidden = kNoKeyboard,
        audioInterrupted = 'Windows does not interrupt the audio of apps.', audioResumed = 'Windows does not interrupt the audio of apps.',
        thermalStateChanged = 'Windows tells apps nothing about how hot the device runs.', windowCutoutsChanged = 'Nothing of the system cuts into a window.',
    },
    linux = {
        windowOrientationChanged = kDesktopFold, windowFoldChanged = kDesktopFold, keyboardShown = kNoKeyboard, keyboardHidden = kNoKeyboard,
        audioInterrupted = 'Linux does not interrupt the audio of apps.', audioResumed = 'Linux does not interrupt the audio of apps.',
        thermalStateChanged = 'Linux offers apps no thermal state of the system.', windowCutoutsChanged = 'Nothing of the system cuts into a window.',
    },
    ios = {
        filesDragged = kFalls,
        appQuitRequested = 'iOS apps never quit on request.', windowFullscreenChanged = kAlwaysFull,
        windowMoved = kNoDesktop,
    },
    tvos = {
        appQuitRequested = 'tvOS apps never quit on request.', windowFullscreenChanged = 'The app always fills the TV in landscape.', windowOrientationChanged = 'The app always fills the TV in landscape.',
        windowFoldChanged = 'The app always fills the TV in landscape.', windowMoved = kNoDesktop, fileOpened = 'An Apple TV shows people no files, so none opens an app.', filesDragged = 'An Apple TV shows people no files, so none falls on the app.', filesDropped = 'An Apple TV shows people no files, so none falls on the app.',
        windowDisplayChanged = kOneTv, displayConnected = kOneTv, displayDisconnected = kOneTv, displayChanged = kOneTv,
        keyboardShown = 'The keyboard of tvOS is a screen of the system over the app.', keyboardHidden = 'The keyboard of tvOS is a screen of the system over the app.', batteryChanged = 'A TV runs on mains power.',
        powerSavingChanged = 'A TV has no low power mode.', windowCutoutsChanged = 'Nothing cuts into the picture of a TV.',
    },
    visionos = {
        filesDragged = kFalls,
        appQuitRequested = 'visionOS apps never quit on request.', windowFullscreenChanged = kAlwaysFull, windowOrientationChanged = kFloating, windowFoldChanged = kFloating, windowCutoutsChanged = kFloating,
        windowMoved = kNoDesktop, windowDisplayChanged = kOneWindow, displayConnected = kOneWindow, displayDisconnected = kOneWindow,
        keyboardShown = kFloatingKeyboard, keyboardHidden = kFloatingKeyboard,
    },
    catalyst = {
        filesDragged = kFalls,
        windowFullscreenChanged = 'The window runs as the iPad window it is.', windowOrientationChanged = 'The window runs as the iPad window it is.',
        windowFoldChanged = 'No Mac folds.', windowMoved = 'UIKit places the window without telling apps where.', windowCutoutsChanged = 'UIKit reports no cutouts for a window on a Mac.',
        windowDisplayChanged = kOneScreen, displayConnected = kOneScreen, displayDisconnected = kOneScreen, displayChanged = kOneScreen,
        keyboardShown = kNoKeyboard, keyboardHidden = kNoKeyboard,
    },
    android = {
        filesDragged = kFalls,
        appQuitRequested = 'Back on the root screen and the recent apps close the activity, which stops the app.', windowFullscreenChanged = kAlwaysFull,
        windowMoved = kNoDesktop,
    },
    web = {
        filesDragged = kFalls,
        appLowMemory = 'Browsers tell pages nothing about memory pressure.', appQuitRequested = 'A page that closes cannot wait for the app.',
        windowMoved = 'A page has no place on a desktop.', powerSavingChanged = 'Browsers tell pages nothing about the power saving mode.',
        thermalStateChanged = 'Browsers tell pages nothing about how hot the device runs.', windowCutoutsChanged = 'Browsers tell pages no shapes of cutouts.',
        audioInterrupted = 'Browsers suspend the audio of the page without telling it why.', audioResumed = 'Browsers suspend the audio of the page without telling it why.',
    },
}

-- The events that a few platforms alone send, with the reason that the others never do.
local kApple = {ios = true, tvos = true, catalyst = true, visionos = true}
local kOnly = {
    {platforms = kApple, reason = 'Only the audio session of iOS and the systems made from it restarts its services.', 'audioServicesReset'},
    {platforms = {web = true}, reason = 'Only browsers hold the sound back until the first tap, click or key.', 'audioUnlocked'},
    {platforms = {android = true}, reason = 'Only Android tells the app through the audio focus that another app interrupts it.', 'interruptionBegan', 'interruptionEnded'},
    {platforms = {android = true}, reason = 'Only on Android an engine that a plugin holds runs on without its window.', 'windowAttached', 'windowDetached'},
    {platforms = {android = true}, reason = 'Only a watch has an ambient mode.', 'ambientChanged'},
}
for platform, reasons in pairs(sources.never) do
    for _, group in ipairs(kOnly) do
        for _, name in ipairs(group) do
            if not group.platforms[platform] then
                reasons[name] = group.reason
            end
        end
    end
end

-- The headless platform has no device, so only the events that the engine or a test causes fire there.
sources.never.headless = {}
for _, name in ipairs(sources.events) do
    sources.never.headless[name] = 'The headless platform has no device.'
end

return sources
