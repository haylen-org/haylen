# 🏠 Smart Home

Smart Home is a wall panel for Atrium House, a simulated home with lighting, climate, entry activity, solar power and connected devices.

## Run

```sh
haylen app run samples/apps/smart-home
```

The panel arranges the overview in three columns on a wide display and wraps cards into a scrollable view on smaller displays. The navigation rail moves to the bottom in compact layouts. Touch, mouse and keyboard can operate the controls.

| Page | What it controls or shows |
| --- | --- |
| Home | The room artwork, power chart, temperature, household status, four scenes and shortcuts for lighting, climate, blinds and sound. |
| Rooms | The lights in the living room, kitchen, bedroom and office. Each room has a power switch, a brightness slider and four light colors. |
| Climate | Target temperature in half-degree steps, Heat, Cool, Auto and Off, and indoor and outdoor measurements. The dial marks the target on the band and the current indoor temperature with a white point. |
| Security | The alarm mode, three door locks and the latest simulated doorbell, entry sensor and delivery events. |
| Energy | Live household use, solar output, charge and grid import or export. The chart plots the solar profile and household draw against the simulated clock. |
| Devices | Blind position, playback and volume for the built-in ambient track, and a simulated wash cycle with pause, resume and restart. |

The simulated clock advances one minute for each second. Scenes coordinate lighting, climate, locks, the alarm and blinds. The speaker plays the packaged Courtyard track locally through Haylen audio. The home, sensors and appliances are simulated.

## Art

The original 1500 × 1050 room artwork uses a city view at dusk, warm fabric and amber lamps against cyan and lavender cove light. Slate surfaces, off-white text and warm and cool accents carry that palette across the interface. The outline icons share rounded strokes. The climate dial draws into a linearly filtered texture so the scale and the arcs remain smooth as the view changes size.

## Verify

The headless tour drives the same controls as the panel through the accessibility tree and checks the resulting home state and audio playback. The iOS UI tests check touch interaction and capture both orientations.

```sh
haylen test --ui samples/apps/smart-home --target ios-simulator
```
