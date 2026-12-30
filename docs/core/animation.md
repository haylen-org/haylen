# 🎬 Animation

This guide explains the context `haylen::animation`, the part of animation that both dimensions share, and its Lua module `haylen.animation`. It covers the loop modes, interpolations and events that every clip player and animator of 2D and 3D speaks, the playhead that moves the time of a clip, and the state graphs that pick and blend the clips of a character from its parameters, with their blend trees, machines of states and travel. The guides of [2D animation](../2d/animation.md) and [3D animation](../3d/animation.md) explain the players of each dimension, and the [`haylen.animation` reference](../lua-api/animation.md) lists every function, option and error.

## One language for both dimensions

Animation in 2D and in 3D uses the same words, so an app that animates sprites, cutout puppets and 3D characters learns one set of ideas:

- A clip is the data of one animation, such as a walk. A sprite animation is the clip of the frames of a sprite.
- A clip player plays one clip with its own time, speed and loop mode.
- An animator holds clips and plays them on what it animates, such as a pose of a skeleton or the nodes of a tree.
- A skeleton is the shared hierarchy of bones of a character, and a pose is the state of one character of it.
- A track is one value that a clip changes over time, such as the turn of one bone, and a key is the value of a track at one moment.
- The rest pose is the pose of a skeleton while no clip moves it.
- A blend mixes clips by their weights, the share that each one gives to the pose. An additive clip holds a change instead of a pose, such as a breath, and adds it to what plays under it.
- A state graph picks which clips an animator plays, and blends them, from the state of the character.

Every one of these objects reports what it passes in the same way. A listener of `object:on('event', listener, {owner})` or `object:on('complete', listener, {owner})` receives one table with the `name` of the event or the clip, the `time` in the clip, the `data` of the event and, for a sprite, the `frame`. The listener ends with its owner, so nothing runs for a scene that is gone.

```lua
local animation2d = require('haylen.animation2d')
local animation3d = require('haylen.animation3d')
local assets = require('haylen.assets')
local gltf = require('haylen.gltf')
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local puppet = tree:add({name = 'puppet', components = {skeleton2d = {}}})
local cutout = animation2d.animator(puppet:addComponent('animator2d', {clip = 'walk', loop = 'loop'}))
cutout.skeleton = assets.load('animation/puppet.skeleton2d')
cutout:on('event', function(event) print('2D', event.name, event.time) end)

local document = gltf.read('models/robot.glb')
local robot = animation3d.newClipPlayer(animation3d.clipFromGltf(document, document.animations[1]), {loop = 'loop'})
robot:on('event', function(event) print('3D', event.name, event.time) end)
```

## Loop modes and interpolations

The loop mode of a clip says what it does at its ends. A clip of `'loop'` starts again from the other end, a clip of `'once'` stops at its end and reports `complete`, and a clip of `'pingPong'` turns and plays the other way. The same three names serve sprite animations, the clips of skeletons and the clips of 3D. A clip of `'once'` on an animator of either dimension holds its last pose once it ends, unless `holding` of the animator, or of its layer, is `false`: then the animator lets go of the pose at the end, and the bones go back to the rest pose under the layers, as a wave that ends hands the arm back to the walk.

The interpolation of a track says how a value runs from one key to the next: `'step'` holds the value, `'linear'` runs in a straight line, `'cubicSpline'` follows the tangents of the keys and `'bezier'` follows the handles of the keys. The tracks of 3D name it for each track, and the keys of a `.skeleton2d` file take `'step'`, `'linear'`, an easing or the four numbers of one Bezier curve, which the one solver of `math::Easing::solveCubicBezierTime` turns into time.

## The playhead

Every clip player of both dimensions moves its time through one `animation::Playhead`. A playhead moves by an amount that is negative to play backward, wraps or turns at the ends as its loop mode says, and finds the events that the move passed, in the order it passed them. A move far longer than the clip, such as the first update after the app was in the background, finds the events of the last few passes alone, so a long pause never floods the listeners. A playhead counts the seconds it played since it started, past the ends of a looping clip, which the exit shares of state graphs measure.

## State graphs

A character often has many clips, and the code that picks the right one grows messy. A state graph moves that choice into data. It has:

- Parameters, values that the game sets, such as `speed`, `grounded` or `facing`. A parameter is a number, a boolean, a trigger or a vector. A trigger is a one-time signal, such as an attack button press.
- States, such as `idle`, `run` and `slash`. Each state plays one clip, the clip of one point of a blend space or a blend tree that mixes clips, or holds a machine of states of its own.
- Transitions, which move from one state to another when their condition holds, such as `'speed > 0.1'`.

The `StateGraph` is the checked description, shared by every character. Each character gets its own `StateGraphPlayer`, which keeps its parameter values and its current state. The game sets parameters, and the player switches the clips of its target. The player never advances the target, so the app still updates its animator. The player evaluates conditions in C++, so only the changes of state reach Lua, through its `'stateChanged'` event.

This graph lets a knight stand and run. The scene sets the speed and updates the player before the animator, so the new clip shows in the same frame:

```lua
local animation = require('haylen.animation')
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local graph = animation.newStateGraph({
    parameters = {speed = 0},
    states = {idle = {clip = 'idle'}, run = {clip = 'run'}},
    initial = 'idle',
    transitions = {
        {from = 'idle', to = 'run', when = 'speed > 0.1'},
        {from = 'run', to = 'idle', when = 'speed <= 0.1'},
    },
})

local Field = {}

function Field:enter()
    local idle, run = assets.texture('sprites/knight/idle.png'), assets.texture('sprites/knight/run.png')
    self.knight = graphics2d.newSprite(idle, {x = 400, y = 300})
    self.animator = animation2d.newSpriteAnimator(self.knight)
    self.animator:add('idle', animation2d.fromGrid(idle, {frameWidth = 192, frameHeight = 192, framesPerSecond = 8}))
    self.animator:add('run', animation2d.fromGrid(run, {frameWidth = 192, frameHeight = 192, framesPerSecond = 12}))
    self.player = graph:newPlayer(self.animator)
    self.speed = 2
end

function Field:update(dt)
    self.player:set('speed', self.speed)
    self.player:update(dt)
    self.animator:update(dt)
end

function Field:render()
    graphics2d.beginScreen()
    self.knight:draw()
end

scene.push(Field)
```

On each update, a player takes at most one transition. It tries the transitions of the higher `priority` first, then the transitions of an outer machine before those of a machine inside it, then the order of the description, and the first one that may fire wins. A transition may fire when:

- It starts from the current state, from a machine that holds it, or from `'any'` state of its machine.
- Its exit share has played. The key `exitShare` is the share of one pass of the clip of the state that must have played, so `1` waits for the end of the clip, and `2` on a looping clip waits for two passes.
- Its condition holds. A transition consumes the triggers its condition reads, so one press fires one attack.

Conditions compare parameters with numbers and join them with `and`, `or` and `not`, which the player evaluates in C++ without a call of Lua. The next example sets the parameter `grounded` from a ray that looks for the ground under the feet of a hero, where `player`, `world` and `hero` are the player, the physics world and the body of the scene. A condition that this grammar cannot express, such as whether a ray finds the ground, comes from a source of parameters: a listener of `player:on('update', ...)` that runs at the start of every update and sets a parameter that the condition reads. A source costs one call of Lua for each player in each update, never one for each clip, frame or bone, and it ends with its owner or its connection, so the conditions of the graph stay the fast path.

```lua
local m = require('haylen.math')

local feet = m.vec2(0, 1)
player:on('update', function(seconds)
    player:set('grounded', world:raycastAny(m.ray2d(hero.position, feet, 4), {ignore = hero}) ~= nil)
end, {owner = self})
```

## Blend spaces

A blend space is a state that places clips at points of a vector parameter, such as the direction a character faces, and plays the clip of the point whose direction lies nearest the direction of the vector. Its points name the directions, so a character of 2D takes four or eight points, one for each way it faces, and a turret takes as many as it has clips. To avoid flicker between two points, a blend space keeps its point until the vector turns past the middle between the two points by an eighth of the angle between them. It also keeps its point while the vector is zero, so a character that stops keeps facing the same way. A change of point keeps the share of the pass that the clip reached, so the steps of a walk stay in rhythm.

## Crossfades and sync

A transition with a `fade` crossfades on the targets that blend clips: the clip of the state before plays on without its events and gives way to the new clip over the seconds of the fade. The `curve` of the transition, an [easing](../lua-api/tween.md#easing) such as `'sineInOut'`, shapes how the share of the new clip grows, so a fade can start slowly and settle smoothly. A transition with `sync = true` keeps two clips of one motion in step. The new clip enters at the share of one pass that the clip before reached, and the clip before follows the new clip at the same share until the fade ends. A walk of one second that turns into a run of half a second at the middle of a stride enters the run at the middle of its stride, and the feet never jump.

A fade may start while another one goes on, such as a hit that breaks into the start of a jump. The new clip then takes over from the pose that shows, and the clips under it go on with their own fades, so the pose never jumps to one of them. An animator keeps up to eight clips that fade out, and past that it lets go of the one that shows the least.

A layer of an animator syncs the same way with `sync = true`: its clip plays at the share of one pass of the clip of the animator in every update, so a run layer that a blend raises over a walk keeps both strides together whatever their lengths. A clip that follows another moves only in an update that moves the time, so a paused animator holds both, and its events still reach the listeners in the order it passes them.

```lua
local animation = require('haylen.animation')

local graph = animation.newStateGraph({
    parameters = {speed = 0},
    states = {walk = {clip = 'walk'}, run = {clip = 'run'}},
    transitions = {
        {from = 'walk', to = 'run', when = 'speed > 3', fade = 0.25, curve = 'sineInOut', sync = true},
        {from = 'run', to = 'walk', when = 'speed <= 3', fade = 0.25, curve = 'sineInOut', sync = true},
    },
})
animator:addLayer('jog', {clip = 'jog', weight = 0, sync = true})
```

## Blend trees

A blend tree mixes many clips at once from the parameters, such as a walk and a run by the speed, a lean to each side, or a wave over the upper body while the legs walk. A state with a `tree` plays it, and its nodes are clips, blends of two and of three inputs, an additive clip over a base, a one-shot that a trigger fires over a base, a scale and a seek of time, a pick of one input with a crossfade, and blend spaces, whose points stand at numbers on a line or at vectors on a plane, where a Delaunay triangulation joins them into triangles. A named tree of `trees` joins any tree as a subtree, so many states share one locomotion. A one-shot that fires and a pick without `sync` start their clips from the start, or from the end for a clip that plays backward, whether by its own `speed` or by a `timeScale` above it.

Each update, the player evaluates the tree into its leaves, the clips with their weights, and hands them to its target. The target blends the clips that override the pose by their weights, which it sums up for each part of each bone, so a bone that the mask of a node leaves out takes the clips beside it whole instead of a share of the rest pose. The clips that add come after them by their weights. A transition between a clip and a tree crossfades the same way as between two clips: the tree comes in along the curve of the fade while the clip under it keeps the rest of the weight, and a tree that fades out goes on with its own clips until the fade ends. The clips under a node with `sync` keep step: the heaviest leads, the others follow its share of a pass, and only the leader reports its events. The heaviest clip of the tree names the clip of the player and measures its exit shares.

```lua
local animation = require('haylen.animation')

local graph = animation.newStateGraph({
    parameters = {speed = 0, wave = 'trigger'},
    states = {
        ground = {tree = {
            node = 'oneShot', fire = 'wave',
            base = {node = 'blendSpace', by = 'speed', sync = true, points = {{input = 'idle', at = 0}, {input = 'walk', at = 1.5}, {input = 'run', at = 5}}},
            shot = {node = 'clip', clip = 'wave', mask = {spine = 1, armRight = 1}},
        }},
    },
})
local player = graph:newPlayer(animator)
player:set('speed', 3)
player:trigger('wave')
```

## Machines and travel

A state with a `machine` holds states, an initial state and transitions of its own, so a large graph splits into parts, such as a machine of the ground and a machine of the air. The graph names the states inside a machine by their paths, such as `'ground/idle'`, a transition to a machine enters its initial state, and a transition from a machine leaves every state inside it, so one transition to `fall` serves every state of the ground.

The function `player:travel(state)` moves a character toward a state along the fewest transitions of the graph, such as from sitting to waving through standing, whatever their conditions say. Each update takes the next transition of the way once the exit share of its state played, with its fade, so the character goes through every state between, and `player:enter` ends the way.

```lua
local graph = animation.newStateGraph({
    parameters = {grounded = true},
    initial = 'ground',
    states = {
        ground = {machine = {initial = 'sit', states = {sit = {clip = 'sit'}, stand = {clip = 'stand'}, wave = {clip = 'wave'}}, transitions = {{from = 'sit', to = 'stand', when = 'false', exitShare = 1}, {from = 'stand', to = 'wave', when = 'false'}}}},
        fall = {clip = 'fall'},
    },
    transitions = {{from = 'ground', to = 'fall', when = 'not grounded', priority = 1}},
})
local player = graph:newPlayer(animator)
player:travel('ground/wave')
```

## Reloading a graph

In development, a saved `.animgraph` file reloads into the graph that every load of the file shares, and each player of the graph follows it at once, as every other asset reloads in place. A player keeps the values of the parameters that the new file names with the same kind, and others take their defaults. It keeps its state where the new file holds a state of the same path, with its time, and when that state now plays another clip, the new clip starts at the share of the pass that the old clip reached. Where the state is gone, the player enters the initial state and emits `stateChanged`. A way that `travel` follows ends, and the trees start their playbacks again. A file that some player cannot play, such as one that names a clip its animator lacks, fails the reload with the reason and leaves the graph and every player as they were.

```lua
-- Play the graph of the file, then save the file with a new state or a new clip: the player follows it.
local player = animation.newStateGraph('animation/villager.animgraph'):newPlayer(animator)
player:on('stateChanged', function(event) print(event.from .. ' to ' .. event.to) end, {owner = self})
```

## Targets of a state graph

A state graph plays on the animation objects of both dimensions, which each give the player what it needs: whether a clip exists, whether it blends trees, the length of a clip, the time of the clip that plays, the seconds that played and the length of one pass, a way to play a clip from a share of its pass with a fade, and a way to blend the leaves of trees. A target that shows one clip at a time, such as a sprite animator, plays no tree, while the animators of both dimensions blend trees and add their clips.

| Target | What the states play | Fade |
| --- | --- | --- |
| A sprite animator of 2D | Its sprite animations. | None, since frames change at once. |
| One sprite of an animated batch of 2D | The animations of that sprite. | None. |
| An animator of 2D, or one of its layers | Its clip, or the clip of that layer, and on its clip the blend trees that add no clip. | The `fade` of each transition crossfades along its `curve`, in step with `sync`. |
| An animator of 3D | Its clips and every blend tree. | The `fade` of each transition crossfades along its `curve`, in step with `sync`, on the bones of its pose and on the nodes of its subtree. |

```lua
local animation = require('haylen.animation')
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')

local graph = animation.newStateGraph({
    parameters = {moving = false, aiming = false},
    states = {idle = {clip = 'idle'}, walk = {clip = 'walk'}, rest = {clip = 'rest'}, aim = {clip = 'aim'}},
    transitions = {
        {from = 'idle', to = 'walk', when = 'moving', fade = 0.2},
        {from = 'walk', to = 'idle', when = 'not moving', fade = 0.2},
        {from = 'rest', to = 'aim', when = 'aiming', fade = 0.1},
        {from = 'aim', to = 'rest', when = 'not aiming', fade = 0.1},
    },
})
local tree, puppet, animator, legs, arms

scene.push({
    enter = function(self)
        tree = nodes2d.tree(scene.world(self))
        puppet = tree:add({name = 'puppet', components = {skeleton2d = {}}})
        animator = animation2d.animator(puppet:addComponent('animator2d'))
        animator.skeleton = assets.load('animation/puppet.skeleton2d')
        animator:addLayer('arms', {clip = 'rest'})
        legs = graph:newPlayer(animator)
        arms = graph:newPlayer(animator, {layer = 'arms'})
        arms:enter('rest')
    end,
    update = function(self, dt)
        legs:set('moving', true)
        arms:set('aiming', true)
        legs:update(dt)
        arms:update(dt)
    end,
})
```

## State graphs from plugins

Plugins of every language that calls C make and play state graphs through two services of the [plugin contract](../tools/contract.md), with the same rules and words as scripts:

| Service | What it does |
| --- | --- |
| `haylen.animation.StateGraphs` | Makes a graph from the JSON of a [`.animgraph`](../lua-api/animation.md#state-graph-descriptions) file and tells its states and its parameters. |
| `haylen.animation.StateGraphPlayers` | Makes the player of a character that the plugin animates by itself, sets the parameters and fires the triggers of a player, moves it, enters a state or travels to one, tells where it stands and calls listeners on its changes of state. |

The function `makeStateGraphPlayer` of `haylen.animation2d.Animators2D`, `haylen.animation2d.SpriteAnimators2D`, `haylen.graphics2d.AnimatedBatches2D` and `haylen.animation3d.Animators3D` makes the player of a character, so the code of a plugin is the same in both dimensions. A player moves only when its owner calls `update`, once in each update of the game and before the animator moves, such as in a hook of the stage `haylen.stage.preUpdate`:

<!-- example
extern HaylenHandle walker;
extern HaylenObject graphsObject;
extern HaylenObject animatorsObject;
extern HaylenObject playersObject;
extern HaylenOwner owner;
struct StudioPlugin {
    void addWalker(std::uint64_t tree, std::uint64_t node);
    void preUpdate(float deltaSeconds, float speed);
};
-->
```cpp
#include "haylen/3d/animation/Animators3DClient.hpp"
#include "haylen/animation/StateGraphPlayersClient.hpp"
#include "haylen/animation/StateGraphsClient.hpp"

void StudioPlugin::addWalker(std::uint64_t tree, std::uint64_t node) {
    const haylen::animation::StateGraphsClient graphs(graphsObject);
    const HaylenHandle graph = graphs.create(owner, {.document = R"({
        "parameters": {"speed": 0, "jump": "trigger"},
        "states": {"idle": {"clip": "idle"}, "walk": {"clip": "walk"}, "jump": {"clip": "jump"}},
        "transitions": [
            {"from": "idle", "to": "walk", "when": "speed > 0.1", "fade": 0.2},
            {"from": "walk", "to": "idle", "when": "speed <= 0.1", "fade": 0.2},
            {"from": "any", "to": "jump", "when": "jump", "fade": 0.1},
            {"from": "jump", "to": "idle", "exitShare": 1}
        ]
    })"});
    walker = haylen::animation3d::Animators3DClient(animatorsObject).makeStateGraphPlayer(tree, node, graph, owner);

    // The player keeps the graph, so the plugin lets go of it.
    graphs.release(graph);
}

void StudioPlugin::preUpdate(float deltaSeconds, float speed) {
    const haylen::animation::StateGraphPlayersClient players(playersObject);
    players.setParameter(walker, "speed", haylen::core::Variant::fromNumber(speed));
    players.update(walker, deltaSeconds);
}
```

Scripts and plugins share graphs and players. The function `getInstance` of both services hands an object to scripts as the `StateGraph` or the `StateGraphPlayer` that they know, and `fromInstance` takes one of a script, so a plugin moves the character of an app by the graph of the app. The function `getValue` of `haylen.assets.Assets` gives the graph of an `.animgraph` file.

### Characters that a plugin animates

A plugin with a character runtime of its own, such as one that plays the rigs of another format, takes the state graphs of the app too. It implements the interface `StateGraphTarget` for its character and hands it to `create` of `haylen.animation.StateGraphPlayers`. The player then picks the states, and the plugin plays what the states name:

- The functions `hasClip`, `canBlend` and `getDuration` tell what the character can play. The player asks for every clip of the graph as it starts, so a graph that names a missing clip fails at once with the name.
- The function `getPlayback` tells where the clip that plays stands, which the exit shares of the transitions read.
- The function `play` starts the clip of a state in a loop, with the seconds and the curve of its fade.
- The function `blend` hands over the clips of the [blend trees](#blend-trees) with their weights in every update while a tree plays, and an empty list once the last tree ended. Each clip carries a `key` that stays the same from one update to the next, by which the plugin keeps the time of the clip. A target that shows one clip at a time leaves out `canBlend` and `blend`, and a graph with a blend tree is refused for it.

This character of a plugin in C++ shows one clip at a time:

<!-- example
struct Rig {
    bool hasMotion(std::string_view motion);
    float getMotionSeconds(std::string_view motion);
    std::string_view getMotion();
    float getTime();
    float getPlayedSeconds();
    void playMotion(std::string_view motion, float share, float fadeSeconds);
};
class RigTarget;
extern RigTarget target;
extern HaylenHandle walker;
extern HaylenObject playersObject;
extern HaylenOwner owner;
struct RigPlugin {
    void addWalker(HaylenHandle graph);
};
-->
```cpp
#include "haylen/animation/StateGraphPlayersClient.hpp"
#include "haylen/animation/StateGraphTargetProvider.hpp"

class RigTarget final : public haylen::animation::StateGraphTargetProvider {
  public:
    explicit RigTarget(Rig& character) : rig(character) {}

    bool hasClip(std::string_view clip) override {
        return rig.hasMotion(clip);
    }
    float getDuration(std::string_view clip) override {
        return rig.getMotionSeconds(clip);
    }
    haylen::animation::StateGraphTargetClient::Playback getPlayback() override {
        return {.time = rig.getTime(), .elapsed = rig.getPlayedSeconds(), .cycleDuration = rig.getMotionSeconds(rig.getMotion())};
    }
    void play(const haylen::animation::StateGraphTargetClient::Play& options) override {
        rig.playMotion(options.clip, options.share, options.fadeSeconds);
    }

  private:
    Rig& rig;
};

void RigPlugin::addWalker(HaylenHandle graph) {
    walker = haylen::animation::StateGraphPlayersClient(playersObject).create(owner, {.graph = graph, .target = target.getClient()});
}
```

The plugin moves the rig itself in every frame, after `update` moved the player, since a player never advances what it plays on. The target serves until the owner ends, so keep it for as long as the plugin runs.

## From C++

The C++ types live in `haylen/animation/`, in the namespace `haylen::animation`: the enums `Loop` and `Interpolation`, the struct `Event` with its `time`, `name` and JSON `data`, the `Playhead`, whose `follow` moves a clip to the share of a pass of another, the `StateGraph`, which `StateGraph::parse` reads from a JSON description through a `core::JsonReader` that names the document, the `BlendTree` of a state, which evaluates into `BlendTree::Leaf` values, and the `StateGraphPlayer`, whose `travel` follows the route that `StateGraph::findRoute` finds. A player drives a `StateGraphPlayer::Target`, an interface of eight methods that every animator of 2D and 3D implements in its nested `StateGraphTarget`, whose `play` takes the `StateGraph::Fade` of the transition with its seconds, `curve` and `sync` and whose `blend` takes the leaves of the trees with the share they take together, so a plugin that brings an animator of its own plays state graphs by implementing the same interface. The plugin adds the asset type `stateGraph`, which reads `.animgraph` files into a `std::shared_ptr<StateGraph>` and reloads a changed file through `StateGraph::replace`, which every `StateGraphPlayer` of the graph follows, so code that changes a graph it made itself calls it too. The built-in plugin `AnimationPlugin` keeps the tracks and the blend nodes that plugins add through the services `haylen.animation.Tracks` and `haylen.animation.BlendNodes`, whose interfaces `TrackProvider` and `BlendNodeProvider` have no dimension, as [tracks and blend nodes of plugins](../2d/animation.md#tracks-and-blend-nodes-of-plugins) describes. The player emits `stateChanged` with the state left and the state entered, and `updating` with the seconds of each update before it reads a parameter.

<!-- example
void example(const std::shared_ptr<haylen::animation2d::SpriteAnimator2D>& animator)
-->
```cpp
#include <memory>

#include "haylen/2d/animation/SpriteAnimator2D.hpp"
#include "haylen/animation/StateGraph.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Log.hpp"

const haylen::core::Json description = haylen::core::Json::parse(R"({
    "parameters": {"speed": 0},
    "states": {"idle": {"clip": "idle"}, "run": {"clip": "run"}},
    "transitions": [{"from": "idle", "to": "run", "when": "speed > 0.1"}, {"from": "run", "to": "idle", "when": "speed <= 0.1"}]
})");
auto graph = std::make_shared<const haylen::animation::StateGraph>(haylen::animation::StateGraph::parse(haylen::core::JsonReader(description, "hero.animgraph")));
// The sprite animator `animator`, a `std::shared_ptr<haylen::animation2d::SpriteAnimator2D>`, holds the animations "idle" and "run".
haylen::animation::StateGraphPlayer player(graph, std::make_shared<haylen::animation2d::SpriteAnimator2D::StateGraphTarget>(animator));
player.stateChanged.connect([](std::string_view from, std::string_view to) { haylen::core::Log::info("{} to {}", from, to); });
player.setNumber("speed", 1.0F);
player.update(1.0F / 60.0F);
```
