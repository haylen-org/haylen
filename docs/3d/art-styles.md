# 🗿 3D art styles

This page says how the 3D models of Haylen look and how to make them. It describes two styles, the stylized one, which runs on every device, and the realistic one, which is made for stronger GPUs. Each style has its proportions, its shapes, its colors, its materials, its light, its budget and its checks. Use it for the samples of this repository, and use it as a recipe for your own games.

A model is light because it spends few triangles. It is never light because somebody left the design out. A figure of 2,000 triangles still has a face, layers of clothes, a pose and a character of its own.

## Pick a style

| Style | How it looks | Use it for | Runs on |
| --- | --- | --- | --- |
| Faceted | Large flat faces with crisp edges, one color for each part and soft gradients over it. | Heroes, knights, monsters, props of a camp or a market. | Every device |
| Rounded | Smooth bodies like toys, bevels on every edge and almost no texture. | Cities, everyday people, vehicles, casual games. | Every device |
| Painted | Simple shapes with wood, stone and cloth painted into the texture. | Villages, interiors, fantasy buildings, carts and horses. | Every device |
| Heroic | Big heads or big muscles, sculpted folds and painted wear, with normal maps. | Heroes seen from close by, bosses, menus that show a character. | Phones of today, consoles and computers |
| Realistic | Human proportions, skin, strands of hair, worn cloth and metal under a natural light. | Adventures, shooters, horror, simulations. | Computers, consoles and the newest phones |

The first three are the stylized family for slow devices. A game keeps to one style. Two styles in one view look like a mistake, even when each model is good.

## What every style shares

- **A story first.** Write one sentence before you model: who this is, what they do and what they carry. A lighthouse keeper has a thick coat, a lamp, a rope and boots with salt on them. The sentence decides every part.
- **A silhouette of its own.** Fill the model with black. A person has to name it from its outline alone, at 64 pixels of height. Give each character one large shape that nobody else has, such as a hat, a cape, horns, a backpack or a weapon.
- **Large, middle and small shapes.** About 70 percent of a figure is large calm shapes, 25 percent middle ones, such as a belt, a collar or cuffs, and 5 percent small ones, such as a buckle or a button. The small ones sit where the eye should go, near the face and the hands.
- **Layers.** Clothes lie over each other with a real thickness: a shirt, a vest over it, a belt over both and a strap across the chest. An edge of cloth or leather is never a paper-thin line.
- **Asymmetry.** One shoulder has a strap, one hip has a pouch, the hair falls to one side. Two equal halves look like a doll.
- **A pose with weight.** The body rests on one leg, the shoulders tilt against the hips and the hands do something. No picture and no idle clip shows a figure with its arms straight out.
- **A face that says something.** Eyes, brows and a mouth show a mood from the distance of the game camera.
- **One light from one side.** A warm key light, a cool fill and a dark contact where parts meet make the shapes read.

## The stylized family

### Proportions

Measure a figure by the height of its own head.

| Figure | Heads tall | Head | Hands and feet |
| --- | --- | --- | --- |
| Small hero, for games seen from far away | 2.5 to 3.5 | Large, with a wide forehead and a small jaw | Large, a hand covers half of the face |
| Everyday person of a rounded city | 4 to 5 | A little large, on a thin body | Simple, but with a thumb |
| Grown hero, soldier, knight | 5.5 to 6.5 | Close to natural | A little large |
| Brute, golem, boss | 5 to 6 | Small, sunk between the shoulders | Huge, a fist as large as the head |

The body tapers. Forearms and boots are wider than the joints above them, and the waist is the narrowest place of a fit figure. A tube of one width is never an arm or a leg.

### The head and the face

1. Start from a block with a clear front, two sides and a jaw, not from a ball. The planes of the cheeks and the jaw catch the light in different tones.
2. The nose is a small wedge that casts a shadow. The ears stand out and hold a darker hollow.
3. The eyes are large and dark in a white or a tinted shape, each with one small highlight on the side of the light. They look at something.
4. The brows are thick shapes of their own, above the skin. Their angle makes the mood: down toward the nose for resolve, up for worry.
5. The mouth is a short line or a plane with a lower lip. A beard is a solid shape with an edge, not a color on the chin.
6. Hair is built of 6 to 14 thick locks that end in points and overlap in one direction, with a fringe that breaks the line of the forehead. A smooth cap is not hair.
7. A neck joins the head to the body, and a collar, a scarf or a beard covers the joint.

### Hands, feet and joints

A hand has a palm, a thumb and either four fingers or one block split into fingers, and it bends around what it holds. Boots have a sole, a heel, a cuff and a toe that points outward. A bare foot has toes. Elbows and knees have at least three rings of vertices, so they keep their volume when they bend.

### Clothes and gear

Each of these is a mesh with thickness of its own: belt, buckle, strap, collar, cuffs, shoulder plates, knee plates, pouches and the hem of a coat. Hems are cut unevenly, and torn cloth has two or three large notches, not many small ones. Armor is built of plates that overlap like tiles, each one with a lighter rim. A weapon is larger than in life, about a fifth, so it reads from far away.

### Props and buildings

- **Nothing is a plain box.** A beam widens at its ends, a wall leans inward, a roof sags in the middle and hangs over the wall. Move the corners of every block by 1 to 5 percent, so no two planks are equal.
- **Build from parts that a person would build with.** A cart has boards, an axle, spokes, handles and what it carries. A house has a stone base, corner posts, a door frame, sills, shutters, a chimney and a step.
- **Bevel what the light touches.** One row of faces on the outer edges, about 2 to 4 percent of the size of the part, gives each edge its highlight. Edges that nobody sees stay sharp.
- **Roofs show rows.** Three to six rows of tiles with an uneven lower edge read as tiles. The single tiles come from the texture or from a few raised ones.
- **Repeat with changes.** Turn, scale and recolor the copies of a tree, a rock or a house, and never place two equal ones side by side.
- **Vehicles have a face.** The front of a car has lamps, a grille and a stance. The wheels are a little too large, the cabin a little too small, and the body has one strong line along its side.

### Nature and ground

- **Trees.** A trunk that bends and spreads into roots, two or three visible branches and a crown of several masses of different sizes. A pine is three to five skirts with uneven edges, each turned against the one below it. A palm has leaves that fold along a rib and droop at different heights. A ball on a stick is not a tree.
- **Rocks.** Tall and low blocks in groups of three or five, with flat tops that catch the light, and small stones around their foot.
- **Cliffs.** Columns of different heights and depths, with grass that hangs over the edge in lobes.
- **Ground.** No large area has one flat color. Paths, worn patches, tufts, flowers, small stones and a slow change of tone break it up, and the terrain rises and falls. Where grass meets a path or water, the edge is a shape and not a blur.
- **Clusters.** Plants and props stand in groups with a large, a middle and a small one, around the places where something happens. Between the groups the ground stays calm.

### Colors

1. Choose five to eight colors for a whole scene and one accent that covers less than a tenth of it. The accent marks the hero, a door or a goal.
2. Every part has a base tone, a darker one that turns toward blue or purple, and a lighter one that turns toward yellow. Never darken a color with gray or black alone.
3. A gradient runs over each figure from the feet, darker and cooler, to the head, lighter and warmer. It pulls the eye to the face.
4. The hero is lighter, darker or more saturated than the ground behind it. Look at a gray version of the capture to check it.
5. Saturated colors stay on small parts. A large wall, a lawn or a sky is a step grayer.

### Where the detail lives

A slow GPU pays for pixels and for tiny triangles, so the detail moves into color:

| Way | What it holds | Cost |
| --- | --- | --- |
| Vertex colors | The base tones, the gradient from the feet to the head and the dark contact between parts. | No texture |
| A palette texture | Every color of a set in one small image with gradients, which all models share, so they draw with one material. | One small texture |
| A painted texture | Grain, bricks, folds, scratches, a face. 512 pixels for a prop, 1024 for a hero. | One texture for each set |
| A normal map | Folds and carved detail of a heroic figure. | One more read, not for the slowest devices |

Paint three things into the color of a stylized model, whichever way you choose. The first is the dark contact where two parts meet, under a hat, a belt or a roof. The second is a thin lighter line along the outer edges, where wear would rub the paint away. The third is the soft gradient of point 3 above. These three make the difference between a gray-box model and a finished one.

In the engine, such a model takes a `lit` material with a `roughness` from 0.7 to 0.95 and no metal, with a lower roughness only on eyes, buckles and wet things. The `toon` [model](materials.md#models-of-a-material) and the [contours](materials.md#contours) fit a comic look, and then the whole game uses them.

### Light

Take a sun from the front left at 35 to 50 degrees of height with one clear shadow, and a sky or an ambient light with a tint that differs from the sun. A warm sun has a blue or a purple shade. Shadows are never black. A figure on a dark ground gets a light from behind that draws its outline. A light fog in the color of the sky separates the far things from the near ones.

### Budgets

The [budgets for slow devices](performance.md#models-for-slow-devices) hold for this family. Spend the triangles of a character like this:

| Part | Share of the triangles |
| --- | --- |
| Head with its hair and hat | 35 percent |
| Hands and what they hold | 20 percent |
| Torso with its layers | 25 percent |
| Legs and boots | 20 percent |

One hero that the camera shows from close by may take up to 4,000 triangles, as long as the whole view keeps its budget. A crowd takes figures of 500 to 800.

## The realistic style

A realistic model holds its detail in textures that a much finer model gave it. The mesh of the game carries the outline and the bends.

### Proportions of people

A grown person is 7 to 7.5 heads tall, and a hero 7.5 to 8. The eyes lie in the middle of the height of the head and stand one eye width apart. The elbows reach the waist, the wrists the hips. Shoulders are about two head heights wide for a man and a little less for a woman. Study photographs that you took or may use, and look at bones and muscles, since a neck, a collarbone and a shoulder are what makes a figure stand.

Never build the face or the body of a real person, and never a character of somebody else.

### Budgets

| What | Triangles, nearest level | Textures |
| --- | --- | --- |
| Main character | 25,000 to 60,000 | Two or three sets of 2048 pixels: head, body, gear |
| Enemy | 12,000 to 30,000 | One or two sets of 2048 pixels |
| Weapon in the hands | 5,000 to 15,000 | One set of 2048 pixels |
| Large prop or vehicle | 10,000 to 40,000 | One or two sets of 2048 pixels |
| Small prop | 300 to 3,000 | A shared set |

These numbers are a start for computers and new phones. Every model has [levels of detail](models.md#levels-of-detail-of-gltf), each with about half of the triangles of the one before, and the textures have one density in the whole scene, about 512 pixels for each meter and twice as much for what the player holds.

### The way from the sculpture to the game

1. **References.** Collect the front, the side and the back in one sheet, the materials and the light. Write down the age, the work and the history of the person.
2. **Blockout.** Set the big shapes and the proportions at the real size in meters. Look at it from every side before any detail.
3. **Sculpture.** Work from large to small: the body, the muscles and folds, then pores, seams and scratches. Folds start at a point of tension, such as an elbow, a knee or a belt, and spread out from it.
4. **The mesh of the game.** Build a new mesh over the sculpture. Loops of faces run around the eyes, the mouth, the shoulders, the elbows and the knees. The outline gets the most vertices.
5. **Texture coordinates.** Cut where a seam of the clothes lies or where nobody looks. Give the head about twice the share of its area.
6. **Baking.** Bake the normals, the occlusion and the curvature of the sculpture into textures of the mesh of the game. Check the result for skewed lines and for gaps at the seams.
7. **Materials.** Paint the base color without any light or shadow in it. The roughness tells the materials apart, so give it as much care as the color.
8. **Skeleton and clips.** Bend every joint to its limit before you animate. Shoulders and hips need helper bones or corrective shapes.
9. **In the engine.** Look at the model under three lights: the sun, a cloudy sky and a lamp in a dark room.

### Materials

| Material | Base color | Roughness | In the engine |
| --- | --- | --- | --- |
| Skin | Red at the nose, the ears and the knuckles, yellow at the forehead, bluish at the jaw | 0.35 to 0.6, shiny at the nose and the forehead | `subsurface` with a reddish `subsurfaceColor`, and the pores in `detailNormalMap` |
| Eyes | A white that is never pure, with a dark rim around the iris | 0.05 to 0.1 on the cornea | A clear shell over the eyeball, and a dark ring where the lid touches it |
| Hair | Cards with several strands each, in three or four layers from the skull outward | 0.3 to 0.5 | The model `hair`, with the alpha mode `mask`, or `hashed` for the thin ends |
| Cloth | Grayer than it looks in a shop | 0.8 to 1 | `sheenColor` for velvet and wool, and the weave in `detailNormalMap` |
| Leather | Darker in the folds, lighter where it rubs | 0.4 to 0.7 | One `lit` material with a roughness texture |
| Metal | The color of the metal, with rust and paint as no metal | 0.2 to 0.6 | `metallic` 1 only on bare metal, 0 on rust and paint |

Dirt, scratches and worn edges follow use. The knees, the elbows, the hem of a coat and the grip of a weapon wear first. Noise spread evenly over a model looks like noise.

### Light, camera and scene

- Light the scene with one environment image or a sky and one strong key light. Exposure keeps detail in the brightest and in the darkest places.
- Use a lens of 35 to 85 millimeters. A wide lens close to a face bends it.
- A place tells what happened there: tracks, stains, broken things and what people left behind. Large shapes frame the view, and the light leads to where the player goes.
- The effects of the image stay weak: a little bloom, a little grain and a tone mapping that keeps the skin natural.
- Enemies belong to the same place as the hero, with the same dust and the same light, and with a silhouette that a player tells from a friend in the dark.

## How to make a model for a sample

The art of the repository is made for it. No model, texture or picture of anybody else enters it, and a reference only teaches the way.

1. Write the sentence of the story and the list of the three to five features that make the thing recognizable.
2. Paint a sheet with the front, the side and the back in one style and one light, with `codex` as `AGENTS.md` describes. Look at it critically before you model anything. A weak sheet gives a weak model.
3. Block the model out in Blender from a script of the sample, with the sheet as its background, and compare the black silhouettes of both.
4. Add the layers and the face, set the normals, and count the triangles for each part.
5. Paint the colors: the tones, the dark contacts, the light edges and the gradient. For the painted, the heroic and the realistic style, project the sheet onto the texture and repaint the seams.
6. Bind the skeleton, pose the figure and play every clip.
7. Export it to glTF, validate it and look at it in the engine, in the scene where it belongs.
8. Review it with the list below, and fix the cause of every point that fails.

## Review

A model lands only when each answer is yes. Look at captures of the front, the side, the back and the view of the game, on WebGPU and on WebGL2.

- [ ] Does its black outline at 64 pixels tell what it is?
- [ ] Does it have the three to five features that its story asks for?
- [ ] Does a character show a face with a mood from the camera of the game?
- [ ] Do the clothes have layers with thickness, and does the hair have locks?
- [ ] Do hands hold things, and do the feet stand on the ground?
- [ ] Is every part free of plain boxes, balls and tubes?
- [ ] Do the colors have a dark contact, a light edge and a gradient?
- [ ] Is it free of large areas of one flat color, on the model and around it?
- [ ] Does it look like its neighbors in the scene, in scale, edges, colors and wear?
- [ ] Do all clips play without a joint that collapses, a part that cuts through another or feet that slide?
- [ ] Does it keep its budget and draw with as few materials as it can?
- [ ] Would a person who never saw the engine take it for a part of a finished game?

## Mistakes that make a model look amateur

| Mistake | What to do |
| --- | --- |
| A ball for the head with two dots for the eyes | Build the planes of the face, the brows, the nose and the jaw |
| Arms and legs of one width, with mittens | Taper them, and add cuffs, a thumb and fingers |
| One flat color for a whole coat | Add the lining, the hem, a belt, folds and the gradient |
| Trees made of three balls | Bend the trunk, show branches and vary the masses of the crown |
| Houses that are boxes with a grid of equal windows | Lean the walls, overhang the roof, add frames, a base and signs of use |
| A lawn or a square of one color up to the horizon | Break it with height, paths, patches, tufts and groups of things |
| Everything at the same size and distance | Place large, middle and small things in groups |
| Detail everywhere | Keep 70 percent calm and put the detail near the face and the hands |
| Bright colors on everything | Keep the saturation for the accent |
| No shade where parts meet | Paint the dark contact into the colors |
