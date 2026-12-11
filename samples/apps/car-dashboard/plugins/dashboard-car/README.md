# 🚘 Dashboard Car

A local plugin of the [car dashboard](../../README.md) that shows its routes on the car display of CarPlay. The car display has a map template with zoom buttons, the previews of the trips with their routes and travel times, and the guidance of the trip that drives, whose maneuvers and travel estimates come from the Lua route as the car drives. The plugin uses the CarPlay and MapKit frameworks of iOS alone. Its native part runs on iOS, and on every other platform `car.available()` is false, so the app leaves the car display alone.

## Lua API

```lua
local car = require('dashboard-car')

if car.available() then
    car.setTrips({
        {id = 1, name = 'Downtown', summary = 'Via Nations Avenue and Lake Drive', details = '4 turns', distance = 12000, seconds = 1100, latitude = 0.054, longitude = -0.004},
    })
    car.onTripStarted(function(event)
        car.startGuidance({trip = event.trip, maneuvers = {
            {kind = 'right', instruction = 'Turn right onto Lake Drive', shortInstruction = 'Turn right', road = 'Lake Drive', distance = 800, seconds = 70,
             lanes = {{angles = {-90, 0}}, {angles = {0}}, {angles = {0, 90}, highlighted = 90, preferred = true}}, laneInstruction = 'Use the right lane'},
            {kind = 'arrive', instruction = 'Arrive at Downtown', shortInstruction = 'Arrive', road = 'Downtown', distance = 11200, seconds = 1030},
        }})
    end, {owner = self})
end
```

| Function | Meaning |
| --- | --- |
| `car.available()` | Whether the native part of the plugin runs on this platform, which only iOS loads. |
| `car.setTrips(trips)` | Hands over the trips that the button `Routes` of the car display previews. Each trip is `{id, name, summary, details, distance, seconds, latitude, longitude}`, with the distance in meters and the time in seconds. Answers `{connected}`, whether a car display shows now. |
| `car.startGuidance(guidance)` | Starts the guidance of the trip `guidance.trip` with the list `guidance.maneuvers`. Each maneuver is `{kind, instruction, shortInstruction, road, distance, seconds, lanes, laneInstruction}`, where `kind` is `left`, `right` or `arrive`, and each lane is `{angles, highlighted, preferred}` in degrees, `0` straight on and `90` to the right. Answers `{connected}`, and fails with the code `invalidParams` for a trip that `setTrips` did not hand over or a list without maneuvers. |
| `car.updateGuidance(progress)` | Tells the guidance where the car is, `{maneuver, distance, seconds, tripDistance, tripSeconds}`, where `maneuver` is the place in the list of the next maneuver and the rest is what remains to it and to the destination. It sends without an answer. |
| `car.endGuidance(arrived)` | Ends the guidance, as an arrival when `arrived` is true and as a cancellation otherwise. Answers `{connected}`. |
| `car.onTripStarted(listener, options)` | Calls `listener` with `{trip}` when the driver starts the trip of that id from its preview. |
| `car.onZoom(listener, options)` | Calls `listener` with `{direction}`, `in` or `out`, when the driver presses a zoom button of the map. |
| `car.onGuidanceEnded(listener, options)` | Calls `listener` with `{}` when the driver presses `End` or the system ends the guidance. |

The listeners return connections and take the `owner` of `options`, as [`handle:on`](../../../../../docs/lua-api/platform.md#handleonevent-listener-options) describes.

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

## Setup

The plugin declares everything CarPlay needs in its `plugin.json`, so the app only lists it in the `plugins` of its `haylen.json`:

- The scene of the car display, an `appleScene` of the role `CPTemplateApplicationSceneSessionRoleApplication` with the delegate `DashboardCarSceneDelegate`, as [scenes of plugins](../../../../../docs/platform/plugins.md#scenes-of-plugins) describes.
- The entitlement `com.apple.developer.carplay-maps`, in Debug and Release alike, and the frameworks `CarPlay.framework` and `MapKit.framework`.

The iOS Simulator honors the entitlement, so the car display works there without a grant. A build for a device signs only with a provisioning profile that holds the entitlement, which Apple grants to a navigation app on request.

## Limits

- The base view of the car display is plain. The map of the dashboard draws through the engine, and the engine draws an output only on the displays that the platform hands it, which the car display is not yet, so the car display shows the templates of CarPlay over a plain view.
- When the person opens the app from the car while it is not running, the car display shows the map template at once, and the routes follow once the person opens the app on the phone, since the trips come from the Lua route.
- No command attaches the CarPlay display of the iOS Simulator without a window, so the UI test `CarPlayTests` of the app runs once the Simulator app of Xcode 26 attached that display and skips itself without it. The CarPlay host of the iOS 26.5 simulator ends as soon as any map template loads, so the car display runs on a simulator of another iOS version, such as iOS 18.6.
