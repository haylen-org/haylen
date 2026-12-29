# 🚘 Rides Car

A local plugin of [Haylen Rides](../../README.md) that shows the app on CarPlay, Android Auto and Android Automotive OS like the leading navigation apps. On CarPlay the app draws its own city map on the whole car display, in the Dashboard of CarPlay and in the instrument cluster of a car that has one, under a map template on the car display whose buttons carry images that the app renders, with the previews of the trips with their routes and travel times, and the guidance of the trip that drives, whose maneuvers and travel estimates come from the Lua route as the car drives. On Android Auto and Android Automotive OS the app draws the same map on the whole car display under a navigation template, with the previews of the trips and the guidance of the trip that drives, as [the section of Android](#android-auto-and-android-automotive-os) describes. The plugin uses the CarPlay and MapKit frameworks of iOS and the Car App Library of AndroidX, the library of Google for the apps of the car. Its native part runs on iOS and Android, and on every other platform `car.supported()` is false, so the app leaves the car display alone.

## Lua API

```lua
local car = require('rides-car')

if car.supported() then
    car.setTripsAsync({
        {id = 1, name = 'Home', summary = 'Via Cedar Street and Linden Street', details = '2 turns', distance = 1900, seconds = 140, latitude = -0.012, longitude = 0.006},
    })
    car.on('tripStarted', function(event)
        car.startGuidanceAsync({trip = event.trip, maneuvers = {
            {kind = 'right', instruction = 'Turn right onto Linden Street', shortInstruction = 'Turn right', road = 'Linden Street', distance = 500, seconds = 36,
             lanes = {{angles = {-90, 0}}, {angles = {0}}, {angles = {0, 90}, highlighted = 90, preferred = true}}, laneInstruction = 'Use the right lane'},
            {kind = 'arrive', instruction = 'Arrive at Home', shortInstruction = 'Arrive', road = 'Home', distance = 1400, seconds = 104},
        }})
    end, {owner = self})
end
```

| Function | Meaning |
| --- | --- |
| `car.supported()` | Whether the native part of the plugin runs on this platform, which iOS and Android load. |
| `car.displays` | The ids of the displays of the car that show the map, which the engine lists among its displays while the car shows them, so the app opens an output on each and draws its map there: `carplay`, the car display, `rides-car.carplay`, `dashboard`, the Dashboard of CarPlay, `rides-car.dashboard`, `cluster`, the instrument cluster, `rides-car.cluster`, and `androidAuto`, the car display of Android Auto and Android Automotive OS, `rides-car.androidAuto`. |
| `car.setTripsAsync(trips)` | Hands over the trips that the button `Routes` of the car display previews. Each trip is `{id, name, summary, details, distance, seconds, latitude, longitude}`, with the distance in meters and the time in seconds. Answers `{connected}`, whether a car display shows now. |
| `car.startGuidanceAsync(guidance)` | Starts the guidance of the trip `guidance.trip` with the list `guidance.maneuvers`. Each maneuver is `{kind, instruction, shortInstruction, road, distance, seconds, lanes, laneInstruction}`, where `kind` is `left`, `right` or `arrive`, and each lane is `{angles, highlighted, preferred}` in degrees, `0` straight on and `90` to the right. Answers `{connected}`, and fails with the code `invalidParams` for a trip that `setTripsAsync` did not hand over or a list without maneuvers. |
| `car.setButtonImagesAsync(scale, images)` | Hands over the images of the buttons, a list of `{name, style, png}` with the bytes of a PNG file of `scale` pixels in a point for each button and each style, `light` or `dark`. The names are `zoomIn`, `zoomOut` and `pan` for the map buttons and `routes`, `close`, `recenter` and `end` for the buttons of the navigation bar. A button shows once its images arrived. Answers `{connected}`, and fails with the code `invalidParams` for an image without a name, a style or the bytes of a PNG file. |
| `car.updateGuidance(progress)` | Tells the guidance where the car is, `{maneuver, distance, seconds, tripDistance, tripSeconds}`, where `maneuver` is the place in the list of the next maneuver and the rest is what remains to it and to the destination. It sends without an answer. |
| `car.endGuidanceAsync(arrived)` | Ends the guidance, as an arrival when `arrived` is true and as a cancellation otherwise, which Android Auto and Android Automotive OS end the same way. Answers `{connected}`. |
| `car.on('tripStarted', listener, options)` | Calls `listener` with `{trip}` when the driver starts the trip of that id from its preview. |
| `car.on('zoom', listener, options)` | Calls `listener` with `{direction}`, `in` or `out`, when the driver presses a zoom button of the map, and with `{factor}`, how much the map grows, when the driver pinches the map of Android Auto or Android Automotive OS or taps it twice. |
| `car.on('clusterZoom', listener, options)` | Calls `listener` with `{direction}`, `in` or `out`, when the car zooms the map of its instrument cluster, such as with a control on the wheel. |
| `car.on('guidanceEnded', listener, options)` | Calls `listener` with `{}` when the driver presses `End` or the system ends the guidance. |
| `car.on('preview', listener, options)` | Calls `listener` with `{trip}` when the driver previews the trip of that id, and with `{}` when the previews close, so the map shows the trip that the driver looks at. |
| `car.on('recenter', listener, options)` | Calls `listener` with `{}` when the driver leaves the panning of the map with `Done`, so the map follows the car again. |

## The maps of CarPlay

The plugin runs three scenes of CarPlay, and hands the view of each to the engine as a display of its own, through `addDisplay` of its context, as [displays from plugins](../../../../../docs/platform/displays.md#displays-from-plugins) describes:

| Scene | Display | What CarPlay draws over the map |
| --- | --- | --- |
| The car display, `CPTemplateApplicationScene`, whose window shows the base view under the templates of the app | `rides-car.carplay` | The map template with its bar, its map buttons, the previews of the trips and the panels of the guidance. |
| The Dashboard, `CPTemplateApplicationDashboardScene`, which CarPlay shows beside other apps, such as the music that plays | `rides-car.dashboard` | The next maneuver of the guidance, or the shortcuts to the first two trips of `setTripsAsync` while nothing guides. The Dashboard takes no touch on the map, and a tap there opens the app on the car display. |
| The instrument cluster, `CPTemplateApplicationInstrumentClusterScene`, on a car whose cluster shows maps | `rides-car.cluster` | The next maneuver of the guidance, and the text "Choose a trip on the car display" while nothing guides. The car zooms the map, which reaches the app as `clusterZoom`. |

Each view holds the engine with the reason `car` from the moment its scene connects until it disconnects, through `holdEngine` of the context, as [the engine without a window](../../../../../docs/core/lifecycle.md#the-engine-without-a-window) describes. So when CarPlay starts the app without the phone, such as when the person opens it from the car or the Dashboard shows it, the app runs its Lua without a window and draws its map at once. On each display:

- The safe area of the view follows what CarPlay draws over the map, and becomes the work area of the display, so the app keeps the car and the street names in the part that shows.
- The day and night of the car become the appearance of the display: the content style of the scene of the car display and of the cluster, and the style of the window of the Dashboard, whose scene tells none.
- The display shows the app while its scene is in the foreground, also while the phone is locked.

In the Dashboard, CarPlay shows the map of an app only while the app guides a trip or offers shortcuts there, and the icon of the app otherwise. So the plugin hands the `CPDashboardController` of the Dashboard a `CPDashboardButton` for each of the first two trips, with the name and the summary of the trip, and a tap on one opens the app on the car display with the previews of the trips and that trip selected, also when the car display connects only after the tap. CarPlay runs the handler of a shortcut while it keeps showing its Dashboard, so the plugin opens the URL of its scheme `urlScheme` through `open` of the scene of the Dashboard, and CarPlay answers by bringing the app to the car display, as a CarPlay scene opens a URL in CarPlay while the app opens it on the phone.

On the car display:

- The map template hides its navigation bar and its map buttons by themselves a few seconds after the last touch, through `automaticallyHidesNavigationBar` and `hidesButtonsWithNavigationBar`, and a tap on the map brings them back, so the map fills the display.
- The map buttons and the buttons of the navigation bar show the images of `setButtonImagesAsync`. Each map button joins its two images in a `UIImageAsset`, so CarPlay shows the one of the day or the night of the car as it is, and CarPlay tints the images of the bar like its own symbols. The bar holds the button of the routes, the button that closes their previews, the button that ends the guidance or the button that leaves the panning, one at a time.
- The previews tell the app which trip the driver looks at, through `preview`, as CarPlay asks a navigation app to show the trip of a preview on its map.
- The third map button opens the panning interface of CarPlay. A pan of a finger, the arrows of the interface and the knob of the car reach the engine as the scroll of the display, which the app reads with `input.mouseScroll(car.displays.carplay)`, and `Done` closes the interface and sends `recenter`.

The listeners return connections and take the `owner` of `options`, as [`handle:on`](../../../../../docs/lua-api/bridge.md#handleonevent-listener-options) describes.

## How the guidance fills each maneuver

The native part turns every maneuver of the Lua route into a `CPManeuver` of the navigation session of the trip:

| Field of `CPManeuver` | Value |
| --- | --- |
| `instructionVariants` | `instruction` and then `shortInstruction`, so CarPlay shows the longest one that fits. |
| `symbolImage` | The symbol of the turn, `arrow.turn.up.left` or `arrow.turn.up.right`, or `flag.checkered` for the arrival. |
| `junctionImage` | A drawing of the crossing from above, with the way of the car in white. |
| `initialTravelEstimates` | The `distance` and `seconds` of the maneuver. |
| `maneuverType` and `roadFollowingManeuverVariants` | The type of the turn or the arrival and the `road` after it, from iOS 17.4. |
| `linkedLaneGuidance` | The lanes and `laneInstruction` as a `CPLaneGuidance`, from iOS 18. |

Every travel estimate shows its distance in the units of the region of the person, in kilometers or miles to a tenth from one of them up, and below that in meters rounded to 10 or in feet rounded to 50. The session shows the next two maneuvers in `upcomingManeuvers`. Every `updateGuidance` updates the travel estimates of the next maneuver and of the trip, and a new `maneuver` moves the list on with the lane guidance of that maneuver.

## Android Auto and Android Automotive OS

On Android the plugin is a navigation app of the [Car App Library](https://developer.android.com/training/cars/apps) of AndroidX, at version 1.8.0. Android Auto runs it on the phone and shows it on the display of the car, and Android Automotive OS runs it on the car itself through the `CarAppActivity` of the library. Both draw the same screens:

| Screen | What the car draws | What the app draws |
| --- | --- | --- |
| The map, a `NavigationTemplate` | The strip of actions with `Routes`, or `End` while a trip drives, the map buttons that zoom in, zoom out and pan with the images of `setButtonImagesAsync`, the next maneuver of the guidance with its lanes and the maneuver after it, and the time, the distance and the arrival of the trip. | The city map on the whole surface of the car display. |
| The routes, a `MapWithContentTemplate` with a list beside the map | The list of the trips of `setTripsAsync`, each with its name, its time, its distance, its summary and `Go`, which starts its guidance, and the map buttons. | The route of the trip that the driver tapped, or of the first trip as the list opens, which `preview` names. |

The surface that the library hands the map screen becomes the display `rides-car.androidAuto` of the engine, through `addDisplay` of the context of the plugin, in the density of the car. On that display:

- The part of the surface that the templates leave free, which the library reports as its visible area, becomes the work area of the display, so the app keeps the car and the street names in the part that shows.
- The dark mode of the car becomes the appearance of the display. The car draws every button itself and tints the images of `setButtonImagesAsync` like its own icons, so the app hands it glyphs alone, and the image of the day serves the night too.
- A pan of the map, with a finger or with the knob of the car once the driver pressed the pan button, reaches the engine as the scroll of the display, which the app reads with `input.mouseScroll(car.displays.androidAuto)`, and the end of the panning sends `recenter`. A pinch or a double tap of the map sends `zoom` with the `factor` of the car.
- The display shows the app while the car shows the map or the routes, and not while the driver uses another app of the car.

The session of the library holds the engine with the reason `car` from its start to its end, through `holdEngine` of the context, so the map keeps drawing while the phone shows another app or sleeps with its screen off, and when the driver opens the app from the car before the phone. The guidance runs a navigation session of the `NavigationManager` of the car, so the car knows that the app guides, and `End` or the car itself ends it with `guidanceEnded`. Every step of the guidance holds the instruction and its short variant, the maneuver with the icon of the turn or of the arrival that the plugin draws, the road and the lanes with the image of the lane to take, and every distance shows in the units of the region of the person, as on CarPlay.

## Setup

The plugin declares everything CarPlay needs in its `plugin.json`, so the app only lists it in the `plugins` of its `haylen.json`:

- The scenes of CarPlay, as [scenes of plugins](../../../../../docs/platform/plugins.md#scenes-of-plugins) describes: an `apple.scene` of the role `CPTemplateApplicationSceneSessionRoleApplication` with the delegate `RidesCarSceneDelegate` for the car display, of the role `CPTemplateApplicationDashboardSceneSessionRoleApplication` with `RidesCarDashboardDelegate` for the Dashboard and of the role `CPTemplateApplicationInstrumentClusterSceneSessionRoleApplication` with `RidesCarClusterDelegate` for the instrument cluster.
- The keys `CPSupportsDashboardNavigationScene` and `CPSupportsInstrumentClusterNavigationScene` of `UIApplicationSceneManifest`, through an `apple.infoPlist` contribution, which tell CarPlay that the app draws its map in the Dashboard and in the cluster.
- The URL scheme of the parameter `urlScheme`, `haylenridecar` unless the app gives another one, in `CFBundleURLTypes` through a `urlScheme` contribution, through which a shortcut of the Dashboard brings the app to the car display.
- The entitlement `com.apple.developer.carplay-maps`, in Debug and Release alike, and the frameworks `CarPlay.framework` and `MapKit.framework`.
- On Android, the Gradle module `android/`, which depends on `androidx.car.app:app` and `androidx.car.app:app-automotive` at version 1.8.0 and declares in its manifest the car app service of the category `androidx.car.app.category.NAVIGATION`, the car API level 7, which the map template with a list needs, and the `CarAppActivity` of Android Automotive OS. Its contribution `android.automotiveUses` with `template` declares the app as an app of the templates of Android Auto in the descriptor that the Android backend writes for the app, and its contribution `android.permissions` gives the manifest of the app the permissions `androidx.car.app.NAVIGATION_TEMPLATES` and `androidx.car.app.ACCESS_SURFACE`, which Android grants at install, so a navigation app shows the navigation templates and draws its own map on the surface of the car display. The library needs Android 10, which the plugin declares as the oldest system version of the app.

A debuggable build of Android takes every host of the car, so the desktop head unit of the Android SDK shows it, while a release build takes only the hosts of Android Auto and Android Automotive OS that the library lists.

The iOS Simulator honors the entitlement, so the car display works there without a grant. A build for a device signs only with a provisioning profile that holds the entitlement, which Apple grants to a navigation app on request. Apple granted it to the bundle identifier `com.haylen.app.rides` of the sample, so a device build signed with a profile that holds it runs the car display on a car or on the CarPlay Simulator.

## Limits

- The app keeps drawing the maps of CarPlay while the phone is locked, which only a device shows, since the simulator does not lock the phone with CarPlay attached.
- No command attaches the CarPlay display of the iOS Simulator without a window, so the UI test `CarPlayTests` of the app runs once the Simulator app of Xcode 26 attached that display and skips itself without it. The CarPlay host of the iOS 26.5 simulator ends as soon as any map template loads, so the car display runs on a simulator of another iOS version, such as iOS 18.6.
- `CarPlayTests` checks the car display and the Dashboard. The map of the instrument cluster shows on a car whose cluster shows maps or on the CarPlay Simulator of the device tools with a physical iPhone, which no automatic check drives.
- When the process of the app ends while its map shows on the car display, as when a UI test ends it, the CarPlay host of the system keeps the scene of that process, and the car display stays blank for the later processes of the app, also when the person picks the app again on CarPlay. An app that the person ends in the app switcher of the phone opens again, since CarPlay leaves it for its home screen of apps first. The app cannot ask CarPlay for a new scene, so `CarPlayTests` leaves CarPlay on its home screen of apps before the app ends, as [scenes of plugins](../../../../../docs/platform/plugins.md#scenes-of-plugins) describes.
- Android Auto shows the map only on the display of the car, since it has no Dashboard of several apps and shows no map in the instrument cluster, so the displays `rides-car.dashboard` and `rides-car.cluster` never connect on Android.
- Android Auto runs on a phone with Android 11 or later and the Android Auto app of Google Play, signed in to a Google account, so no emulator of the Android SDK runs it. The UI test `CarDisplayTests` of the app runs the same screens on an emulator of Android Automotive OS, where the car app runs on the car itself, and skips itself on an emulator or a phone without the feature of the car.
