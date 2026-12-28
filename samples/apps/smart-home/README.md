# 🏠 Haylen Home

Haylen Home is a wall panel for Atrium House, a simulated home with lighting, climate, entry activity, solar power and connected devices.

## Run

```sh
haylen app run samples/apps/smart-home
```

On a wide screen, such as a tablet, a wall panel or a television, a rail at the side opens the pages and the first page shows the whole home in three columns. On a phone the columns stand under each other in a scrollable view and the rail becomes a bar at the bottom. Touch, a mouse, the keyboard, a gamepad and a TV remote operate every control.

| Page | What it controls or shows |
| --- | --- |
| Home | The house with its four scenes, tiles that turn the lights, climate, blinds and sound on and off, a player for Courtyard, the thermostat, the doors, laundry and battery, the energy of the week and the weather with the way of the sun. |
| Rooms | The living room, kitchen, bedroom and office each have a power switch, a brightness slider and four light colors, and two buttons turn every light of the house on and off. |
| Climate | The target moves by half-degree steps. The ring of the dial lights up to the target, orange while it heats, blue while it cools and green on its own, and a dot marks the temperature of the room. Heat, Cool, Auto and Off control the simulation. |
| Security | The alarm mode, three door locks and the latest simulated doorbell, entry sensor and delivery events. |
| Energy | Live solar output, household use, charge and grid exchange, the bars of the week and a chart of the solar output and the household use of today in kilowatts, which shows its values under a finger, a pointer or the focus. |
| Scenes | Arrive home, Away, Movie and Night set the lights, climate, locks, alarm and blinds together. |
| Devices | Blind position, playback and volume for the ambient track, and a wash cycle that can pause, resume or start again. |

The simulated clock advances one minute per second. The energy bars show the six days before today and what today used so far, in kilowatt-hours. A dashed line marks a usual day, the mean of those six, and a pale bar shows where today ends when the rest of it goes as usual. The words over the bars compare the chosen day with a usual one, and today with the same hours of it, so a day that is half over never looks like a day that saved energy. The home, weather, sensors and appliances are simulated. The player uses Haylen audio to play, pause and seek in the bundled Courtyard track.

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

## Design

The file `source/style.lua` holds the whole look as data, and `source/parts.lua` makes the card, the row, the tile and the thermostat that every page shares, so a control looks and answers the same everywhere.

Two ideas carry the look. What is on or chosen is lit: a tile, a scene, a segment and the main button take a warm paper color with dark ink, as a window with the lamp on. Color carries meaning alone: amber for light and energy, blue for cooling, orange for heating and green for what is safe.

| What | Values |
| --- | --- |
| Grounds | Page `#0E1114`, card `#181C21`, control `#262C33`, groove `#3A434D` |
| Ink | Text `#F4F6F8`, small text `#A6B0BA`, both above the contrast of 4.5 to 1 on every ground |
| Lit | Paper `#F6F0E4` with ink `#1C1913` |
| Tones | Amber `#FFB84D`, blue `#62B6FF`, orange `#FF8F66` and green `#5FD0A5` |
| Spaces | 4, 8, 12, 16 and 24 units |
| Corners | 28 for a card, 20 for a tile, 16 for a control, round for a switch and a round button |
| Type | Figtree in 18, 21, 22, 24, 34, 44 and 92 units, where a unit is three quarters of a point |

| State | How a control shows it |
| --- | --- |
| Normal | The control color, one step lighter than its card. |
| Pointed at | One step lighter. |
| Pressed | Two steps lighter, and slightly smaller. |
| Focused | A white ring of 3 units, 3 units away from the control. |
| On | The lit paper with dark ink. A switch turns amber. |
| Disabled | Half as strong, such as the button that opens blinds that are open. |

The dial, the bars of the week, the way of the sun, the bar of the loads and the window with its blinds are component kinds of the app in `source/kinds/`, which `ui.addComponent` adds and whose `paint` draws them from shapes. They stay sharp at any size and density, and the bars stand on whole pixels. The chart of today is the `ui.chart` of the engine.

The icons are one family of SVG files on a grid of 24 with a stroke of 1.75, round ends and one color, which the theme tints. The photograph of the room is 1440 × 1120 pixels and shows a pearl gray sofa and a city view at dusk. The font [Figtree](content/fonts/figtree-license.txt) comes under the SIL Open Font License. The watch app takes the same colors on black, orange for the lights, teal for the blinds and coral for the washer, with outline symbols, those of the system on the Apple Watch and drawn ones on Wear OS.

## Verify

The headless tour acts through the accessibility tree to check scene selection, lighting, energy day selection, temperature, security, playback, seeking, device controls and the requests of a watch. The iOS tests exercise touch and check that the home stays as the person left it, which the Android test checks too. The tests of watchOS and Wear OS turn lights on and off from the watch while the app of the phone is closed. They run on the watch paired with the phone, as [the UI tests of watches](../../../docs/tools/testing.md#watches) describe.

```sh
haylen app test samples/apps/smart-home --target ios-simulator
haylen app test samples/apps/smart-home --target android
```
