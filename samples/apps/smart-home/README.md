# 🏠 Haylen Home

Haylen Home is a wall panel for Atrium House, a simulated home with lighting, climate, entry activity, solar power and connected devices.

## Run

```sh
haylen app run samples/apps/smart-home
```

On a wide display the icon rail opens the panels. The overview places the living room and energy next to weather, daylight and music, with temperature and device switches on the right. The cards wrap into a scrollable view on smaller displays and the navigation bar moves to the bottom. Touch, mouse and keyboard operate the controls.

| Page | What it controls or shows |
| --- | --- |
| Home | Living room and scene shortcuts, five selectable days of energy use, live device power, weather, daylight, the temperature setpoint, a player for Courtyard and device switches. |
| Rooms | The living room, kitchen, bedroom and office each have a power switch, a brightness slider and four light colors. |
| Climate | The target moves by half-degree steps. The dial marks the target with a white point and the indoor reading with a blue point. Heat, Cool, Auto and Off control the simulation. |
| Security | The alarm mode, three door locks and the latest simulated doorbell, entry sensor and delivery events. |
| Energy | Live household use, solar output, charge and grid exchange. The chart plots the solar profile and household draw against the simulated clock. |
| Scenes | Arrive home, Away, Movie and Night set the lights, climate, locks, alarm and blinds together. |
| Devices | Blind position, playback and volume for the ambient track, and a wash cycle that can pause, resume or start again. |

The simulated clock advances one minute per second. The energy bars show four preceding days and the running total for today. The home, weather, sensors and appliances are simulated. The player uses Haylen audio to play, pause and seek in the bundled Courtyard track.

The home stays as you left it. The autoload `source/house.lua` holds the home from the start of the app, with or without a window, and keeps the lights, blinds, locks, alarm, climate, scene, volume and wash cycle in the [preferences](../../../docs/lua-api/preferences.md). The clock, the weather and the readings start again with the app. The launch argument `--fresh-home` starts the app with a home that nobody touched yet.

## On the watch

The local plugin of `plugins/home-watch/` brings a watch app to the iPhone app, for the Apple Watch, and to the Android app, for the watches of Wear OS. Both do the same. The watch app lists the rooms with their lights, blinds and washer, and a switch turns each one on or off. A tap wakes the app of the phone in the background when it is closed. Its Lua changes the home and answers with the new state, so the switch moves only once the home did. An open panel shows the change in the same moment, and the panel shares its own changes with the watch.

The complication shows how many lights are on. The large one also shows the scene and the locked doors. On the Apple Watch it fits the circular, corner, inline and rectangular places of a watch face and the Smart Stack. On Wear OS it comes as a short text, a ranged value and a long text, and a tile shows the scene, the lights and the doors next to the face.

| What | Command |
| --- | --- |
| Run on the iPhone simulator and its paired watch | `haylen app run samples/apps/smart-home --target ios-simulator` |
| Test the app of the Apple Watch | `haylen app test samples/apps/smart-home --target ios-simulator --ui-test HomeWatchTests` |
| Run on an Android phone or emulator and its paired watch | `haylen app run samples/apps/smart-home --target android` |
| Test the app of Wear OS | `haylen app test samples/apps/smart-home --target android --ui-test HomeWatchTests` |

A build for iPhones compiles the watch app too, so Xcode needs its watchOS platform. An Android emulator reaches a Wear OS emulator once the Device Manager of Android Studio paired the two, and the phone needs a system image with Google Play. The [README of the plugin](plugins/home-watch/README.md) describes the Lua API and the way of a request.

## Art

The original room photograph is 1440 × 1120 pixels. It shows a pearl gray sofa and a city view at dusk, with green, cyan, violet and cobalt cove lighting. Charcoal surfaces and pastel readings keep the controls legible. The energy bars, daylight arc and two-tone dial are drawn into linearly filtered textures. The interface uses the Haylen symbol and rounded outline icons. The watch app takes the same colors on black, orange for the lights, teal for the blinds and coral for the washer, with outline symbols, those of the system on the Apple Watch and drawn ones on Wear OS.

## Verify

The headless tour acts through the accessibility tree to check scene selection, lighting, energy day selection, temperature, security, playback, seeking, device controls and the requests of a watch. The iOS tests exercise touch, capture both orientations and check that the home stays as the person left it, which the Android test checks too. The tests of watchOS and Wear OS turn lights on and off from the watch while the app of the phone is closed. They run on the watch paired with the phone, as [the UI tests of watches](../../../docs/tools/testing.md#watches) describe.

```sh
haylen app test samples/apps/smart-home --target ios-simulator
haylen app test samples/apps/smart-home --target android
```
