# 🚗 Haylen Dashboard

Haylen Dashboard is an interactive electric-vehicle cockpit sample. Its 16:9 cockpit has a cyan-to-amber instrument ring, perspective road and traffic in the centre, navigation and trip data on the left, battery and vehicle status on the right, and separate climate zones around the dock. The portrait layout stacks the same instruments and controls. The dock's five screens use the navigation card as their content area, leaving the driving instruments and climate controls visible.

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
| iOS touch and orientation tests | `haylen test --ui samples/apps/car-dashboard --target ios-simulator` |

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

## Implementation and verification

| Module | Responsibility |
| --- | --- |
| `scenes/cockpit.lua` | Owns the dashboard scene, assets, update loop, safe-area layout and rendering. |
| `drive.lua` | Route, drivetrain, energy, traffic and vehicle state. |
| `layout.lua`, `cluster.lua`, `panels.lua`, `map.lua` | Instrument placement, gauge and road, cards, projected city and route. |
| `controls.lua`, `console.lua`, `media.lua` | Retained controls, in-dash tabs and local audio. |
| `tour.lua` | Automatic checks for route transitions, regeneration, climate, cruise, trip reset, dock navigation and media state. The headless player starts the tour automatically. |
| `ui-tests/apple/OrientationTests.swift` | Captures the iOS app in both orientations and exercises the map, climate, music, phone, trip and driving settings with touch. |

## Style guide

The cockpit uses a navy-black background, luminous blue panel edges and soft blue, violet and green gradients. The speed scale uses cyan, blue, magenta and amber. Energy and lane assistance use mint green, traction and ABS use amber for intervention, and heated seats use orange dots.

The header uses the official horizontal Haylen logo for dark backgrounds. The bezel and line icons are original vectors in `content/ui/` and `content/icons/`. The gauges, route, chart, and lane and power effects are drawn with [Haylen 2D primitives](../../../docs/lua-api/graphics2d.md). The two pearl-white car illustrations use the dark outline and cel shading of the [sample art guide](../../games/tiny-island/README.md#art) and linear filtering. The cabin and dock use the [retained UI](../../../docs/lua-api/ui.md) so pointer, touch and focus navigation share the same controls.
