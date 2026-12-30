# 🖼️ Model atlases

This guide explains how a game of 2D shows models of 3D: what a model atlas is, how a sprite draws the picture of a model, how models play and turn, their light and shadows, the size of a picture, what makes a picture draw again and what each one costs.

## What a model atlas is

A game of 2D draws sprites, and a character that is a model of 3D saves the painting of every frame of every direction. A model atlas turns such models into pictures while the game runs. It keeps the models in a world of its own, looks at them from one angle without perspective, and draws each one into a small area of a texture. The area is the cell of the model, and the texture is a page of the atlas. A sprite then draws the cell like any other picture, between the tiles, the trees and the other sprites of the game.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local scene = require('haylen.scene')

local game = {}

function game:load()
    self.camera = graphics2d.newCamera()
    self.x, self.y = 0, 0
    self.atlas = graphics3d.newModelAtlas({unitsPerMeter = 90, owner = self})
    self.hero = self.atlas:addModel(assets.load('models/hero.glb'))
end

function game:render()
    graphics2d.beginWorld(self.camera)
    graphics2d.draw(self.hero.texture, self.x, self.y, self.hero.sprite)
end

scene.push(game)
```

The option `unitsPerMeter` says how many units of the design one meter spans along the view, so a hero of 1.8 meters is about 160 units high at 90. The option `pitch` is the angle that the camera looks down by, from 0 at the side of the models to a quarter turn right over them, and `yaw` turns the camera around them. One atlas has one angle and one light, as the art of one board has, and a game with two boards of different angles makes two atlases.

## The sprite of a model

The property `sprite` of a model holds the options of [`graphics2d.draw`](../lua-api/graphics2d.md#graphics2ddrawtexture-x-y-options): the area of the page, the size, the pivot and the blend. The pivot is the origin of the model, which most files put between the feet, so the position of the sprite is the point of the ground where the character stands. A sort by that position puts the character before and behind the trees.

The page and the area may change when a model comes and when the size of the window does, so read `texture` and `sprite` in every frame that draws them. The atlas keeps one table for each model and writes the new values into it, so the read allocates nothing. Copy the table to add options of your own:

```lua
local options = {}
for key, value in pairs(hero.sprite) do
    options[key] = value
end

options.rotation = 0.2
graphics2d.draw(hero.texture, x, y, options)
```

The colors of a page are multiplied by their alpha, which the blend `'premultiplied'` of the sprite takes. The renderer maps the light to the colors of the screen before it multiplies them, so the smooth edge of a model blends into any background without a dark or a bright line.

A new model draws its first picture at the end of the frame that added it. Until then its sprite is transparent, with its final size.

## Animation and direction

The property `node` is the root of the copy of the model, the same node that [`model:instantiate`](models.md#placing-a-model-in-a-tree) returns. Its animator plays the clips, a turn of the node turns the character, and its materials, morph weights and child nodes change as everywhere else:

```lua
local animation3d = require('haylen.animation3d')
local m = require('haylen.math')

local animator = animation3d.animator(hero.node:component('animator3d'))
animator.clip = 'Walk'
hero.node.rotation = m.fromAxisAngle(m.up(), heading)
```

The picture stays in its place on the screen while the node turns. A move of the node moves the model inside its picture, so move the sprite to move the character.

The property `paused` of the atlas holds every clip and behavior still, such as while a menu is open.

## The size of a picture

A model without a size takes a picture that holds it whole at any turn around the up axis, at rest and through every clip of its file. The atlas plays the clips once on the processor when the first copy of a model comes, so an arm that swings wide is never cut. A clip that carries the whole model away, such as a walk with the motion in its root, makes a large picture. Name the size of such a model, in units of the design:

```lua
local guard = atlas:addModel(assets.load('models/guard.glb'), {width = 120, height = 160, scale = 1.2})
```

The option `scale` makes the model larger than its file. What a pose of your own code moves out of the picture is cut at its edge.

The pictures follow the pixels of the screen. A picture takes as many pixels as its sprite covers, so it is as sharp as the rest of the game, and the atlas places and draws every picture again when the size of the window changes. A game whose camera zooms in sets `resolution` to the largest zoom, and a value below 1 draws fewer pixels.

## The light of the models

An atlas starts with a sun from the upper left and a soft light from the sky and the ground. The properties `sun` and `ambient` are lights of its world, which take any color, strength and direction, and `renderWorld` takes an [environment](environment.md) for reflections:

```lua
atlas.sun.direction = m.vec3(-1, -2, -0.5)
atlas.sun.intensity = 2.5
atlas.ambient.intensity = 0.6
atlas.renderWorld.environment = lighting3d.newEnvironment({sky = 'studio'})
```

The lights shine on every model of the atlas. The lights that a file brings, such as the lamp of a miner, are left out with a line in the log, since they would shine on the models beside it too. Draw a soft ellipse under the sprite to ground it on the board, since no model of an atlas casts a shadow on the canvas:

```lua
graphics2d.drawEllipse(x, y, 34, 12, m.color(0, 0, 0, 0.3))
graphics2d.draw(hero.texture, x, y, hero.sprite)
```

## Shadows of a model on itself

An arm shades the body and a hat shades the face once the atlas asks for `shadows`:

```lua
self.atlas = graphics3d.newModelAtlas({unitsPerMeter = 90, shadows = true, owner = self})
```

The sun of the atlas then casts the shadow of each model on the model itself and never on another one. Turn the option on for models that are large on the screen, such as the heroes of a battle or the figures of a shop, whose shapes read better with it. Leave it off for a crowd of small pictures, where nobody sees it, since it has a price:

- Each cell keeps free room beside it, as far as the shadow of the model could fall. With the camera and the sun that an atlas starts with, a person takes about half as much of the page again, and an animal twice as wide as it is high about a fifth more. An atlas that looks straight down on tall models can take more than twice the page. The picture and the sprite keep their size.
- The models that changed draw once more, into the shadow map.
- A sun that turns changes the light, so every cell draws again in each frame of its turn. The pages take a new layout only once the sun turned farther than the free room allows, which is about 4 degrees for a sun that keeps turning. Turn the sun of a day in steps, such as once in a few seconds, to keep the cells still between them.

The property `castingShadows` tells whether the sun casts them now. It casts none while it shines nearly across the view, within about 14 degrees of a right angle to it, and none while the room of a model is larger than the device draws. The log says once why, the models draw on without shadows, and they come back once the sun turns or the model leaves.

The atlas turns `castsShadows` of its sun on and off by itself, so ask for shadows with the option. The other lights of the atlas shine on every model, so a shadow of theirs would fall on the models beside it.

The room follows the meshes at rest and through the clips of the file. A pose of your own code that reaches farther may shade the model beside it.

## What a cell keeps out

Nothing of one model reaches the picture of another. The renderer draws each cell inside its own edges, and an atlas turns off everything that reads the pixels around a pixel: the effects and post effects of a camera, the antialiasing by name, such as `'smaa'`, and the automatic exposure. The samples of the option `samples` smooth the edges instead. Each cell also holds a border of two pixels around its picture, so the linear filter of a sprite never reads the cell beside it.

For the same reason some things do not show in a cell. Outlines are left out, and a transmissive material, such as clear glass, shows no surface behind it. A model of gaussian splats raises an error, and an instance that the app adds to the `renderWorld` itself shows in no picture. Draw such a model with a camera of its own into a [render target](rendering.md#views-into-render-targets).

## What an atlas costs

A cell draws again only in the frames in which its model shows something else: a bone or a node that moved, a material that changed, a light of the atlas or a surface that moves with the time, such as water. A character that stands still costs nothing but its sprite. The cells that changed in a frame draw together in one view for each page, so a hundred walking characters are one view of 3D and not a hundred.

Fifty sprites of the same model in the same pose are one cell drawn fifty times. Add the model once and draw its sprite at every place, such as for a crowd of soldiers that march in step, and add it a few times more, each at another time of its clip, for a crowd that looks less alike.

```lua
for _, place in ipairs(soldiers) do
    local step = marching[place.group]
    graphics2d.draw(step.texture, place.x, place.y, step.sprite)
end
```

A page is a texture of `pageSize` pixels on each side, 1024 at first, and an atlas adds pages as models come. A model larger than a page gets a page of its own size. The method `model:remove` gives the room of a model to the next one, and `atlas:destroy`, or the end of the `owner` of the atlas, lets the models and the pages go.

## From C++

The function `Graphics3DPlugin::createModelAtlas` makes the atlas, and `ModelAtlas3D::addModel` returns the handle `AtlasModel3D` of a model:

<!-- example
haylen::core::Lifetime getLifetime();
void example(haylen::core::Engine& engine, const haylen::graphics3d::Model3D& model, haylen::math::Vec2 place)
-->
```cpp
#include "haylen/2d/graphics/Sprite2D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/ModelAtlas3D.hpp"

auto& graphics = engine.getService<haylen::graphics3d::Graphics3DPlugin>();
const std::shared_ptr<haylen::graphics3d::ModelAtlas3D> atlas = graphics.createModelAtlas(engine, {.unitsPerMeter = 90.0F}, getLifetime());
const haylen::graphics3d::AtlasModel3D hero = haylen::graphics3d::ModelAtlas3D::addModel(atlas, model, {.scale = 1.2F});

const haylen::graphics3d::AtlasModel3D::Sprite picture = hero.getSprite();
const haylen::graphics2d::Sprite2D sprite{.texture = hero.getTexture(), .source = picture.source, .position = place, .size = {picture.width, picture.height}, .pivot = {picture.pivotX, picture.pivotY}};
```

The sprite draws with the blend `Premultiplied`. The class behind the pages, `ViewCells3D`, is public too: a renderer of a plugin gives `Renderer3D::renderCells` an image, its cells and the instances that show in each one, and the renderer draws the ones that changed.

The field `shadows` of the options asks for the shadows, and `ModelAtlas3D::isCastingShadows` tells whether the sun casts them.

The [reference](../lua-api/graphics3d.md#modelatlas3d) lists every option and property.
