# 🍳 Recipes

Each recipe is a small app that does one thing people often want, such as a character that jumps or a menu. Its page holds the whole `source/main.lua`, which needs no other file, says what the app does and which keys it takes, and links the guides behind it.

To try one, make an app with `haylen app new my-app`, put the code of the page in its `source/main.lua` in the place of what is there and start it with `haylen app run my-app`. For a recipe of 3D, first remove the key `graphics3d` from the `haylen.json` of the new app, whose empty list `features` leaves 3D out. Then change one thing at a time: a saved file reloads in the running app.

The tests of the engine play every recipe and fail when one raises an error, as the [testing guide](../tools/testing.md#the-recipes-of-the-docs) describes. The file [`llms.txt`](../llms.txt) is a short guide for an AI that writes apps, and it starts from these recipes.

## 2D

| Name | Description | Link |
| --- | --- | --- |
| 🎞️ Animated sprite | Frames of a sheet that play while a figure walks, and a hop with a tween. | [`animation-2d.md`](animation-2d.md) |
| 🎥 Camera | A camera that follows a player inside the limits of a map, zooms and shakes. | [`camera-2d.md`](camera-2d.md) |
| 🚗 Car | A car with springs that drives over hills, seen from the side. | [`car-2d.md`](car-2d.md) |
| 🏃 Character | A hero that runs, jumps, climbs a slope and passes up through a platform. | [`character-2d.md`](character-2d.md) |
| 🔦 Light | A torch and a lamp in a dark room, with shadows. | [`light-2d.md`](light-2d.md) |
| ✨ Particles | A fire, and sparks where the person clicks. | [`particles-2d.md`](particles-2d.md) |
| 📦 Physics | Crates and balls that fall, pile up and follow the pointer. | [`physics-2d.md`](physics-2d.md) |
| 🏹 Top-down hero | A hero seen from above who walks, aims and shoots at enemies. | [`top-down-2d.md`](top-down-2d.md) |

## 3D

| Name | Description | Link |
| --- | --- | --- |
| 🤖 Animation | A robot made of parts that waves with a clip and hops with a tween. | [`animation-3d.md`](animation-3d.md) |
| 🛰️ Camera | A camera that orbits, comes closer and goes to what the person clicks. | [`camera-3d.md`](camera-3d.md) |
| 🏎️ Car | A car with four wheels on a field of boxes, with a camera behind it. | [`car-3d.md`](car-3d.md) |
| 🧍 Character | A character that walks where the camera looks, climbs a ramp and stairs and jumps. | [`character-3d.md`](character-3d.md) |
| 💡 Light | A sun, a lamp and a spot with shadows, each with a key. | [`light-3d.md`](light-3d.md) |
| 🎆 Particles | A campfire whose logs burn and light the ground, and bursts of sparks. | [`particles-3d.md`](particles-3d.md) |
| 🧱 Physics | A wall of crates that a thrown ball breaks. | [`physics-3d.md`](physics-3d.md) |
| 📻 Sound | A radio that flies in a circle and sounds from its place. | [`sound-3d.md`](sound-3d.md) |

## Every app

| Name | Description | Link |
| --- | --- | --- |
| 🎮 Gamepad and touch | One map of actions for the keyboard, gamepads, remotes and controls on the screen of a phone. | [`gamepad-and-touch.md`](gamepad-and-touch.md) |
| 📋 Menu | A title screen, a game and a pause menu over it. | [`menu.md`](menu.md) |
| 💾 Saved game | A game that saves itself and goes on from there at the next start. | [`save-game.md`](save-game.md) |
| ⚙️ Settings | A settings screen whose choices stay for the next start. | [`settings.md`](settings.md) |
| 🔊 Sound | Sounds and music made in code, and a volume. | [`sound.md`](sound.md) |
| 🗂️ Tabs and sheets | An app with two tabs, a sheet that adds and changes a note, an alert and a light look. | [`tabs-and-sheets.md`](tabs-and-sheets.md) |
| ✅ To-do list | An app of interface with a text field, a list and a file. | [`to-do-list.md`](to-do-list.md) |
