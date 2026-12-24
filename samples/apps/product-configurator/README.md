# 🛋️ Haylen Configurator

Haylen Configurator is an app sample of a product configurator: a made-up lounge chair stands in a showroom of 3D, and the person turns around it, makes it their own and reviews the order. Every fabric, finish and price is fake data, and the chair is built from the primitives of the engine, so the sample carries no model file and no picture of a product. The person saves the chair they made as a 3D file.

## Run

```sh
haylen app run samples/apps/product-configurator
```

On a wide window the options sit in a card beside the chair, and on a narrow one, such as a phone held upright, they sit under it. A drag or one finger turns the camera around the chair, a right drag or two fingers pan it, and the wheel, a pinch or the triggers bring it closer or farther, while the arrows and the sticks move between the options once the options hold the focus. The remote of a television stays on the options and the bar, and the buttons of the views turn the chair. The camera always frames the chair in the part of the screen that the bar and the options leave free.

| Part | What it shows |
| --- | --- |
| The chair | A render world in the light of a room of high dynamic range, whose window, softbox and strip light the metal legs mirror, with the chair on a round floor, its shadow and ambient occlusion, seen through a camera that an orbit control turns. |
| Options | The name and price of the chair and a row for each part, Fabric, Legs and Arms, with the choice that the person picked and its swatch. A row opens the choices of its part in the stack of the card. |
| Choices of a part | Five fabrics, four finishes of the legs or three kinds of arms, each with what it adds to the price. The chair takes a choice as soon as it is picked, so the person compares them on the chair. |
| Look from | The front, the side and above, where the orbit control eases the camera. |
| Notes on the chair | A card for each part that a 3D anchor holds by its point of the chair, with a line down to it, fading while the chair covers that point. |
| Save as a 3D file | A sheet that writes the chair with the chosen materials into `exports/dune-lounge-chair.glb` in the storage of the app, with a spinner and a button that cancels. Each save replaces the file before it. On macOS, Windows and Linux the sheet shows the whole path and copies it, and any program that reads glTF opens the file. The other systems keep the storage of an app to the app alone, which the sheet says. An app that hands the file to other apps there takes a plugin with the share sheet of the system. |
| Review | A sheet with each part, its price and the total, which puts the chair in the cart and tells so in a toast. |
| Start over | An alert that asks before the chair goes back to its choices as it comes. |
| View in your room | Where the device sees the room around it, such as a phone in a browser with augmented reality or a phone with a plugin that brings its runtime, a session of augmented reality in place of the showroom. A ring lies where a ray from the middle of the view meets the floor, the chair goes there on an anchor that turns it to face the person, with a soft shadow under it, in the light of the room where the runtime estimates it and behind what stands in front of it where the runtime measures the depth of the room. Done or the back button go back to the showroom. The option shows only where a runtime grants augmented reality or asks for it. |

The class of the chair builds it as a tree of 3D nodes in any world, so the showroom and the room of the person each hold one, and the root of the tree is what the file holds. Its meshes keep their data in memory, which the export writes. Each choice of a fabric or a finish has a material of its own, so a new choice is a swap of the materials of the parts it covers. The arms in the finish of the legs take the material of the legs, and the armless chair takes its arms out of the tree, so they are not in the file either.

## Look

The app looks like a calm showroom of warm paper, ink and clay, in the default font of the engine.

| Role | Color |
| --- | --- |
| Paper, the window and the backdrop | `#F1EDE6` |
| Surface of the cards | `#FBF9F5` |
| Ink, the text | `#2B2724` |
| Muted text | `#7A7168` |
| Clay, the accent | `#C7744F` |
| Lines | `#E3DCD1` |

- Light. A room of plaster walls and a clay floor with a tall window on the left, a softbox under the ceiling and a strip light on the right, painted as the panorama `content/environments/showroom.hdr` by `tools/generate-environment.py`, and one soft key from the front left that casts the shadow, at the exposure and the neutral tone mapping that show the fabrics in the colors of their swatches. The view shows the paper of the app behind the chair in place of the room.
- Sizes. The chair is 0.82 meters wide, 0.80 meters tall and 0.81 meters deep, on a floor of 3 meters around it. The interface keeps its size in points on every screen, with a card of options 440 units wide beside the chair and a bar 76 units tall.
- Shapes. Rounded boxes with soft edges for the upholstery, tapered legs and round swatches with a thin ring, which the app draws as SVG at run time.

## Verify

The headless player of the SDK runs the app with a tour by itself: it turns the camera to each side, picks a fabric, legs and arms, hides and shows the notes, saves the chair as a 3D file, reviews the order, puts the chair in the cart, asks before starting over and starts over, logs every step and quits.

```sh
build/sdk/desktop-release/macos-arm64/bin/haylen-headless samples/apps/product-configurator
```
