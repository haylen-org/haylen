-- The events that come from the platform, and why each platform never sends some of them, as the tables of "docs/core/lifecycle.md" describe.
local sources = {}

sources.events = {
    'appActive', 'appInactive', 'appBackground', 'appLowMemory', 'appQuitRequested', 'linkOpened', 'fileOpened',
    'windowResized', 'windowFocusGained', 'windowFocusLost', 'windowFullscreenChanged', 'windowOrientationChanged', 'windowFoldChanged', 'windowSafeAreaChanged', 'windowMoved', 'windowDisplayChanged',
    'displayConnected', 'displayDisconnected', 'displayChanged',
    'keyboardShown', 'keyboardHidden', 'networkOnline', 'networkOffline',
    'audioInterrupted', 'audioResumed', 'audioRouteChanged', 'systemThemeChanged', 'batteryChanged', 'powerSavingChanged', 'thermalStateChanged', 'timeZoneChanged', 'gamepadConnected', 'gamepadDisconnected',
}

local kDesktopFold = 'A window of a desktop counts as landscape and reports no fold.'
local kNoDesktop = 'The window has no desktop.'
local kNoKeyboard = 'There is no keyboard on the screen.'
local kAlwaysFull = 'The app always fills its window.'
local kOneTv = 'The TV is the only display of the app.'
local kOneScreen = 'UIKit shows a Mac Catalyst app only the screen of its window.'

sources.never = {
    macos = {
        windowOrientationChanged = kDesktopFold, windowFoldChanged = kDesktopFold, keyboardShown = kNoKeyboard, keyboardHidden = kNoKeyboard,
        audioInterrupted = 'macOS does not interrupt the audio of apps.', audioResumed = 'macOS does not interrupt the audio of apps.',
    },
    windows = {
        windowOrientationChanged = kDesktopFold, windowFoldChanged = kDesktopFold, keyboardShown = kNoKeyboard, keyboardHidden = kNoKeyboard,
        audioInterrupted = 'Windows does not interrupt the audio of apps.', audioResumed = 'Windows does not interrupt the audio of apps.',
        thermalStateChanged = 'Windows tells apps nothing about how hot the device runs.',
    },
    linux = {
        windowOrientationChanged = kDesktopFold, windowFoldChanged = kDesktopFold, keyboardShown = kNoKeyboard, keyboardHidden = kNoKeyboard,
        audioInterrupted = 'Linux does not interrupt the audio of apps.', audioResumed = 'Linux does not interrupt the audio of apps.',
        thermalStateChanged = 'Linux offers apps no thermal state of the system.',
    },
    ios = {
        appQuitRequested = 'iOS apps never quit on request.', windowFullscreenChanged = kAlwaysFull,
        windowMoved = kNoDesktop,
    },
    tvos = {
        appQuitRequested = 'tvOS apps never quit on request.', windowFullscreenChanged = 'The app always fills the TV in landscape.', windowOrientationChanged = 'The app always fills the TV in landscape.',
        windowFoldChanged = 'The app always fills the TV in landscape.', windowMoved = kNoDesktop, fileOpened = 'An Apple TV shows people no files, so none opens an app.',
        windowDisplayChanged = kOneTv, displayConnected = kOneTv, displayDisconnected = kOneTv, displayChanged = kOneTv,
        keyboardShown = 'The keyboard of tvOS is a screen of the system over the app.', keyboardHidden = 'The keyboard of tvOS is a screen of the system over the app.', batteryChanged = 'A TV runs on mains power.',
        powerSavingChanged = 'A TV has no low power mode.',
    },
    catalyst = {
        appQuitRequested = 'Mac Catalyst ends the app on Quit without asking it.', windowFullscreenChanged = 'The window runs as the iPad window it is.', windowOrientationChanged = 'The window runs as the iPad window it is.',
        windowFoldChanged = 'No Mac folds.', windowMoved = 'UIKit places the window without telling apps where.',
        windowDisplayChanged = kOneScreen, displayConnected = kOneScreen, displayDisconnected = kOneScreen, displayChanged = kOneScreen,
        keyboardShown = kNoKeyboard, keyboardHidden = kNoKeyboard,
    },
    android = {
        appQuitRequested = 'Back on the root screen and the recent apps close the activity, which stops the app.', windowFullscreenChanged = kAlwaysFull,
        windowMoved = kNoDesktop,
    },
    web = {
        appLowMemory = 'Browsers tell pages nothing about memory pressure.', appQuitRequested = 'A page that closes cannot wait for the app.',
        windowMoved = 'A page has no place on a desktop.', linkOpened = 'A page is the link that opened it.', powerSavingChanged = 'Browsers tell pages nothing about the power saving mode.',
        thermalStateChanged = 'Browsers tell pages nothing about how hot the device runs.',
        audioInterrupted = 'Browsers suspend the audio of the page without telling it why.', audioResumed = 'Browsers suspend the audio of the page without telling it why.',
        audioRouteChanged = 'The audio of the page follows the browser without telling the page.',
    },
}

-- The headless platform has no device, so only the events that the engine or a test causes fire there.
sources.never.headless = {}
for _, name in ipairs(sources.events) do
    sources.never.headless[name] = 'The headless platform has no device.'
end

return sources
