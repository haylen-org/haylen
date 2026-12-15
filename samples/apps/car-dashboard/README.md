# 🚗 Car Dashboard

Car Dashboard is an interactive electric-vehicle cockpit sample. Its 16:9 cockpit has a cyan-to-amber instrument ring, perspective road and traffic in the centre, navigation and trip data on the left, battery and vehicle status on the right, and separate climate zones around the dock. The portrait layout stacks the same instruments and controls. The dock's five screens use the navigation card as their content area, leaving the driving instruments and climate controls visible.

## Run the dashboard

Run from the root of the repository.

```sh
haylen app run samples/apps/car-dashboard
```

| Where | Command |
| --- | --- |
| iPhone or iPad simulator | `haylen app run samples/apps/car-dashboard --target ios-simulator` |
| Apple TV simulator | `haylen app run samples/apps/car-dashboard --target tvos-simulator` |
| Android emulator | `haylen app run samples/apps/car-dashboard --target android --device <serial>` |
| Browser | `haylen app run samples/apps/car-dashboard --target web` |
| iOS touch, orientation and CarPlay tests | `haylen test --ui samples/apps/car-dashboard --target ios-simulator` |

## Use the controls

Click or tap a control. Tab, the arrow keys, the gamepad directions and the TV remote move focus. Enter, Space, the gamepad south button and the remote Select button activate it.

| Control | Behaviour |
| --- | --- |
| Map | Search opens the destination picker. Plus and minus change map zoom. The compass switches between travel direction and north up. The selected route updates the next turn, distance, ETA and arrival state. |
| Climate | Each zone adjusts in 0.5 °C steps. **AUTO** switches between automatic climate and off. The seat icon cycles through off and three heating levels. Both zones contribute to the cabin temperature. |
| Home | The main cockpit with the instruments, route, road and vehicle status. |
| Navigation | Selects one of three fictional city routes and starts the corresponding drive. |
| Music | Plays, pauses and changes two original local tracks. The volume is adjustable and playback continues while visiting the other tabs. |
| Phone | Simulates a call to a fictional contact with ringback, a connected timer and a hang-up control. Music volume lowers during the call. |
| Apps | Shows Trip A, resets the trip counters and restarts the selected route. |
| Settings | Controls Eco mode, lane highlighting, wet-road traction and braking, the cruise target and simulation pause. |

## Simulation

The car starts on a repeatable drive at 87 km/h with 72% battery. It slows before turns and on approach to the destination. The model uses rolling resistance, aerodynamic drag and acceleration to estimate power. Braking can recover battery energy. The consumption chart keeps a rolling history of net energy per distance, and tyre pressure and coolant indication follow the drive. On a wet road the traction and ABS indicators respond to simulated intervention.

The sample owns all its data. The road scene, GPS map, battery, climate, instruments, connectivity indicators and telephone are simulated. Local music plays through `haylen.audio`. An embedded deployment needs a vehicle-specific, validated data source and a device integration for its display and controls. Keep the sample's simulation separate from any vehicle bus or safety-critical system.

## CarPlay

On iOS the dashboard also drives CarPlay through its local plugin [`dashboard-car`](plugins/dashboard-car/README.md), the way the leading navigation apps do. The app draws its own map on the whole car display, where CarPlay draws its map template, its panels and its buttons over it, in the Dashboard of CarPlay and in the instrument cluster of a car that has one, where CarPlay draws the next maneuver over it. The plugin adds each of them as a [display of the engine](../../../docs/platform/displays.md#displays-from-plugins) and holds the engine while CarPlay shows them, so CarPlay alone starts the app and its map. The cockpit opens an output on each, with a map of `car-map.lua` of its own, whose camera, names and night follow its display, and which draws:

- the city around the car from `city.lua`, which the map of the cockpit shares: avenues wider and brighter than the streets, each road over a casing, blocks of several sizes with buildings of three shades over soft shadows, plazas, small parks with trees, the large Linden Park and Mirror Lake along Lake Drive
- the route of the guidance in royal blue over a dark casing with quiet chevrons that point the way, the part already driven calmer, and a red pin at the destination, all of a size in points at every zoom
- the car as a white disc with a blue arrow over a soft shadow, at three quarters of the height of the part that the panels leave free
- a camera that turns with the car and keeps more of the road ahead in view, closes in on the next turn as the car comes near it, glides when CarPlay shows or hides its panels and its bar, shows the whole trip north up beside the panel with room for the name of its destination while the driver previews it, and moves with a pan of CarPlay until `Done` brings it back to the car
- the names of the street of the car, of the streets of the route, of the avenues in view, of the destination and of the lake and the park, at 16 points with a halo, inside the part that the panels leave free, never over one another or the car and never upside down
- far out, as in the preview of a whole trip, a calm overview, where the blocks merge into one soft fill, only the main avenues stay as thin dim lines and the lake and the park keep their shapes, while the details fade in and out with the zoom, so nothing pops
- a day palette of warm sand, white streets, pale yellow avenues, green parks and blue water, and a night palette of navy blocks, blue avenues, dark green parks, deep blue water and a cyan route, which take the content style of CarPlay at once and cross over half a second when it changes

The map of the car display pans and previews the trips that the driver looks at there, the Dashboard follows the car, and the car zooms the map of its cluster by itself. CarPlay takes buttons only from its templates and gives the map no touch, so the map draws no button of its own. The engine renders the images of every button in the style of the map instead, in `car-buttons.lua`, and the plugin hands them to the map template: round badges for the zoom and pan buttons of the map, one for the day and one for the night, and glyphs for the buttons of the navigation bar, which CarPlay tints like its own symbols. The bar and the map buttons hide a few seconds after the last touch and come back with a tap on the map, so the map fills the display. The zoom buttons zoom the map of the cockpit, the car display and the Dashboard. The bar button of the routes previews the three routes with their streets, distance and travel time, and `Go` starts the route on the dashboard and its guidance on the car display. The guidance shows the next maneuvers of the Lua route, each with its instruction, turn symbol, crossing, lanes, distance and time, in the panels of CarPlay, and follows the car as it drives, until it arrives or the driver ends it with the bar button. A route that the console of the dashboard starts gets its guidance on the car display too.

To see it in the iOS Simulator, run the app on an iPhone simulator of iOS 18, open that simulator in the Simulator app of Xcode 26, attach its CarPlay display with I/O > External Displays > CarPlay and open Car Dashboard there. Its home button moves between the home screen of apps and the Dashboard, which shows the map of the app with the guidance, or with shortcuts to the first two trips while nothing guides. The device tools of Xcode 27 attach a CarPlay display only to a physical iPhone, and the CarPlay host of the iOS 26.5 simulator ends as soon as any map template loads. The plugin declares the entitlement `com.apple.developer.carplay-maps`, which the simulator honors, while a device needs a provisioning profile with that entitlement, which Apple grants to navigation apps on request. Apple granted it to the bundle identifier `com.haylen.cardashboard`, so a device run with a profile that holds it shows the car display on a real car or on the CarPlay Simulator of the device tools.

The car display has limits that the [plugin](plugins/dashboard-car/README.md#limits) explains:

- The app keeps drawing the maps of CarPlay while the phone is locked, which only a device shows, since the simulator does not lock the phone with CarPlay attached.
- No command attaches the CarPlay display of the simulator without a window, so `CarPlayTests` runs once that display is attached and skips itself without it.
- The map of the instrument cluster shows on a car whose cluster shows maps or on the CarPlay Simulator of the device tools with a physical iPhone, which no automatic check drives.
- When the process of the app ends while its map shows on the car display, the CarPlay host of the system keeps the scene of that process and the car display stays blank for the later processes of the app, so `CarPlayTests` leaves CarPlay on its home screen of apps before the app ends.
- CarPlay gives the app its Dashboard scene only in the process that it starts for its Dashboard as its display attaches while the app is installed, and no later process of the app gets it. So `CarPlayTests` holds one test, which does not start the app itself: it asks `haylen test --ui` to turn the CarPlay display off and on through the menu of the Simulator app, and attaches to the process that CarPlay starts. That run needs the session of the desktop, the permission to control "System Events" in "Automation" and an entry in "System & App Protection Override" of "Privacy & Security" for the app that runs `haylen`, which macOS grants for each app that it controls, so that entry lists the Simulator app with "Always", as [the testing guide](../../../docs/tools/testing.md) describes.
- The CarPlay display of the simulator shows the night of the car, so the day palette shows on a device or on the CarPlay Simulator, which tell the day of the car.

## Implementation and verification

| Module | Responsibility |
| --- | --- |
| `scenes/cockpit.lua` | Owns the dashboard scene, assets, update loop, safe-area layout and rendering. |
| `drive.lua` | Route, drivetrain, energy, traffic and vehicle state. |
| `layout.lua`, `cluster.lua`, `panels.lua`, `map.lua` | Instrument placement, gauge and road, cards, projected city and route. |
| `controls.lua`, `console.lua`, `media.lua` | Retained controls, in-dash tabs and local audio. |
| `guidance.lua` | Turns the routes into the trips, maneuvers and progress of the car display, and follows what the driver does there. |
| `city.lua`, `car-map.lua`, `car-buttons.lua` | The city that the map of the cockpit and the maps of CarPlay draw, the map of each display of CarPlay with its camera, labels and palettes, and the images of the buttons of the car display. |
| `plugins/dashboard-car/` | The scenes of the car display, the Dashboard and the instrument cluster of CarPlay, the map template, trip previews and navigation session on iOS. |
| `tour.lua` | Automatic checks for route transitions, the trips, maneuvers and progress of the car display, the camera, preview, labels and night of its map, the drawing of the maps of the car display, the Dashboard and the cluster and the images of its buttons, regeneration, climate, cruise, trip reset, dock navigation and media state. The headless player starts the tour automatically. |
| `ui-tests/apple/OrientationTests.swift` | Captures the iOS app in both orientations and exercises the map, climate, music, phone, trip and driving settings with touch. |
| `ui-tests/apple/CarPlayTests.swift` | Connects the car again and attaches to the process that CarPlay starts without the phone. Then it opens the app on the CarPlay display, checks the map buttons and that the bar and the buttons hide by themselves and come back with a tap, previews the routes, checks that the Dashboard shows the map of the app with the shortcut to a trip, taps it to preview that trip on the car display, starts it and follows its guidance to the next maneuver and along Lake Drive with the phone on its Home Screen, checks that the Dashboard shows that guidance over the map of the app, and ends it. |

## Style guide

The cockpit uses a navy-black background, luminous blue panel edges and soft blue, violet and green gradients. The speed scale uses cyan, blue, magenta and amber. Energy and lane assistance use mint green, traction and ABS use amber for intervention, and heated seats use orange dots.

The header uses the official horizontal Haylen logo for dark backgrounds. The bezel and line icons are original vectors in `content/ui/` and `content/icons/`. The gauges, route, chart, and lane and power effects are drawn with [Haylen 2D primitives](../../../docs/lua-api/graphics2d.md). The two pearl-white car illustrations use the dark outline and cel shading of the [sample art guide](../../games/tiny-island/README.md#art) and linear filtering. The cabin and dock use the [retained UI](../../../docs/lua-api/ui.md) so pointer, touch and focus navigation share the same controls.
