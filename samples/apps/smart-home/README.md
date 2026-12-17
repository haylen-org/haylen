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

## Art

The original room photograph is 1440 × 1120 pixels. It shows a pearl gray sofa and a city view at dusk, with green, cyan, violet and cobalt cove lighting. Charcoal surfaces and pastel readings keep the controls legible. The energy bars, daylight arc and two-tone dial are drawn into linearly filtered textures. The interface uses the Haylen symbol and rounded outline icons.

## Verify

The headless tour acts through the accessibility tree to check scene selection, lighting, energy day selection, temperature, security, playback, seeking and device controls. The iOS tests exercise touch and capture both orientations.

```sh
haylen test --ui samples/apps/smart-home --target ios-simulator
```
