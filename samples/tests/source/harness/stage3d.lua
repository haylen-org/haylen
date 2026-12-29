-- The base of the tests of 3D: one shared stage where every test shows its subject the same way, a plinth with squares of a meter under a clear sky that darkens with the light of the scene, one sun that casts the shadows over a neutral sky fill, ambient occlusion where things touch, one palette of materials, labels beside what they name and a legend band, and a camera that frames the subject whole in the part of the view that the overlays leave free. A test names the box of its subject with `look`, and the stage frames it, orbits around it and frames it again with F, the right stick pressed or a double tap on empty space. Several render worlds that a test compares share the play area in panes. Every device reaches the handles, the camera and the action: the mouse and a finger select and drag the marker of a handle they press on, which shows a bright outline and the arrows and squares of the move gizmo of the engine while it is selected, drag those arrows and squares to move the handle along the axes of the world, turn the camera when they press elsewhere and act where they tap, the wheel and a pinch move the camera closer, and the arrows, WASD, the left stick, the directional pad and the swipes of a TV remote move what the stepper `Move` picks, the aim cursor, the camera or a handle, while the right stick turns the camera, Z and X and the triggers move it closer, C and the shoulder buttons pick the next handle, and Space, Enter, the south button and select act at the aim cursor. The devices live in the `StageInput` of the stage under `input`, so a test keeps `orbit`, `input` and the fields whose names start with `stage` or `subject` for the harness, overrides only the hooks `act`, `hold`, `press`, `hint` and `drawViews` among the methods of the stage besides those of scenes and of `Test`, and gives its own methods other names than the methods of `Stage3D.owned`, which the stage checks as it starts.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local text = require('haylen.text')
local ui = require('haylen.ui')

local Labels3D = require('harness.labels3d')
local OrbitView = require('harness.orbit-view')
local Results = require('harness.results')
local StageInput = require('harness.stage-input')
local Test = require('harness.test')

local Stage3D = haylen.class('Stage3D', Test)

-- How many worlds the test shows, each in a pane of its own, and the height of the band over each pane that holds its title, its plate or the legend, in the units of the screen.
Stage3D.panes = 1
Stage3D.caption = 52

-- The turn of the camera around the vertical and the angle it looks down at the start, in radians.
Stage3D.yaw = math.rad(-25)
Stage3D.pitch = math.rad(28)

-- The palette of the stage in the art style of the repository: the base color of each material in sRGB, its roughness and its metalness, which the swatches of the legend take too, so a color means the same in the world and in the legend.
Stage3D.palette = {
    ground = {color = '#FFF1DDB0', roughness = 0.9},
    scenery = {color = '#FF7A8296', roughness = 0.8},
    stone = {color = '#FFD9D0BF', roughness = 0.8},
    body = {color = '#FF4D8FE8', roughness = 0.55},
    resting = {color = '#FF8FA3C4', roughness = 0.6},
    accent = {color = '#FFFFC93C', roughness = 0.45},
    good = {color = '#FF3BB88F', roughness = 0.55},
    bad = {color = '#FFF0473E', roughness = 0.55},
    soft = {color = '#FF9B6FE0', roughness = 0.65},
    wood = {color = '#FFB07A45', roughness = 0.7},
    metal = {color = '#FFD6D9DE', roughness = 0.35, metallic = 1},
    rubber = {color = '#FF2A2C33', roughness = 0.9},
    glass = {color = '#59C8E6FF', roughness = 0.1},
    water = {color = '#9E3E8AD9', roughness = 0.15},
}

-- The plinth under the subject: its height, the radius of its edges, how wide its frame of wood is and how far the frame lies under its top, and the room it leaves around the footprint of the subject, in meters.
Stage3D.plinthHeight = 0.25
Stage3D.plinthRadius = 0.06
Stage3D.frameWidth = 0.12
Stage3D.frameDrop = 0.05
Stage3D.plinthRoom = 1.5

-- The share of the larger side of the free part of a pane that a framed subject fills at the least and at the most.
Stage3D.leastFill = 0.65
Stage3D.mostFill = 0.85

-- The methods of the stage that a test calls or the harness calls on every 3D stage, which a test that names one of its own methods after them would replace. A test overrides only the hooks `act`, `hold`, `press`, `hint`, `drawViews` and `hasPendingSteps`.
Stage3D.owned = {'checkOwned', 'cancel', 'isTouring', 'look', 'ground', 'rig', 'material', 'label', 'setLabel', 'showLabel', 'moveLabel', 'removeLabel', 'screenBox', 'placeLabels', 'legend', 'legendColor', 'title', 'needBand', 'addHandle', 'eye', 'renderWorld', 'nodesWorld', 'shiftOrigin', 'rayAt', 'hasDrawn', 'covers', 'checkFraming', 'checkHiddenOverlays', 'drawBands', 'drawLegend', 'paletteColors'}

function Stage3D:init(entry)
    Stage3D.super.init(self, entry)
    self:checkOwned(Stage3D)
    self.orbit = OrbitView({owner = self, panes = self.panes, caption = self.panes > 1 and self.caption or 0, yaw = self.yaw, pitch = self.pitch})
    self.input = StageInput(self)
    self.stageMaterials = {}
    self.stageLabels = Labels3D(self)
    self.stageLegend = nil
    self.stageTitles = {}
    self.stageOverlays = {}
    self.stageFramings = 0
end

-- A test that names a method of its own after a method that the harness calls breaks the stage, so the harness stops it at once with the name to change, on every platform and on the headless player alike. The `owner` is the stage class whose list `owned` names its methods, such as `Stage3D` or a stage that extends it.
function Stage3D:checkOwned(owner)
    for _, name in ipairs(owner.owned) do
        if self[name] ~= owner[name] then
            error(string.format('The test %s defines the method "%s", which the 3D stage of the harness calls. Give the method of the test another name.', self.entry.code, name), 3)
        end
    end
end

-- Names the subject of the test, which the camera frames whole: the table `options` takes the `bounds`, the box of what the test is about without the plinth and the scenery around it, the `yaw` and the `pitch` the camera starts at, and the fixed `distance` of a test whose checks measure what the camera sees at a known distance. A later call frames a new subject from the turn of the camera as it stands, or from its own `yaw` and `pitch` when it names them, such as a test that shows one of several scenes at a time.
function Stage3D:look(options)
    local orbit = self.orbit
    orbit.yaw = options.yaw or orbit.yaw
    orbit.pitch = options.pitch or orbit.pitch
    orbit.distance = options.distance
    self.subjectBounds = options.bounds
    for _, pane in ipairs(orbit.panes) do
        pane.sun.direction = OrbitView.sunDirection(orbit.yaw)
    end
    orbit:frame(options.bounds, options.yaw ~= nil or options.pitch ~= nil)
end

-- Puts the plinth under the subject in a pane, or in every pane: a slab with rounded edges in a frame of wood whose top lies at the ground, as large as the footprint of the subject with room around it, or as the `size` of the options, a `Vec2` of meters along `x` and `z`, around the `center` of the options. Its top shows squares of 1 meter and lines every 5 meters, which tell scale and motion. The plinth takes the shadows of the subject and casts none, since nothing lies under it and a caster with a surface shader would draw the shadow tiles of the spot and point lights again in every frame. The `world` of the options, a render world of the test, takes the plinth instead of the panes. Returns the instance of that world or of the first pane.
function Stage3D:ground(options)
    options = options or {}
    local bounds = self.subjectBounds
    local size = options.size
    local center = options.center
    if not size then
        local room = Stage3D.plinthRoom * 2
        size = m.vec2(bounds.max.x - bounds.min.x + room, bounds.max.z - bounds.min.z + room)
    end
    if not center then
        center = bounds and m.vec2((bounds.min.x + bounds.max.x) / 2, (bounds.min.z + bounds.max.z) / 2) or m.vec2(0, 0)
    end
    local height = Stage3D.plinthHeight
    local mesh = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(size.x, height, size.y), radius = Stage3D.plinthRadius, segments = 4}))
    local material = self:material('ground')
    local placed = {mesh = mesh, materials = {material}, transform = m.compose({center.x, -height / 2, center.y}), castsShadows = false}
    local border = Stage3D.frameWidth * 2
    local frame = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(size.x + border, height, size.y + border), radius = Stage3D.plinthRadius * 1.6, segments = 5}))
    local framed = {mesh = frame, materials = {self:material('wood')}, transform = m.compose({center.x, -height / 2 - Stage3D.frameDrop, center.y}), castsShadows = false}
    if options.world then
        options.world:add(framed)
        return options.world:add(placed)
    end
    local first
    for index = 1, #self.orbit.panes do
        if not options.pane or options.pane == index then
            self:renderWorld(index):add(framed)
            local instance = self:renderWorld(index):add(placed)
            first = first or instance
        end
    end
    return first
end

-- The sun and the sky of a pane, the first by default, which a test changes where its idea needs other light. A test that takes the rig of a pane sets its shadows itself, and the stage no longer fits them to the subject.
function Stage3D:rig(pane)
    local each = self.orbit.panes[pane or 1]
    each.ownRig = true
    return {sun = each.sun, sky = each.sky}
end

-- The material of a name of the palette, made once for each name and options: `doubleSided`, `alphaMode`, `emissive`, the strength in candela per square meter by which the material glows in its own color, and `opacity`, the alpha of a material that shows what lies behind it. The ground takes the surface with its squares, which reads the color as a value of its own.
function Stage3D:material(name, options)
    options = options or {}
    local key = string.format('%s %s %s %s %s', name, tostring(options.doubleSided or false), options.alphaMode or '', tostring(options.emissive or 0), tostring(options.opacity or 1))
    local material = self.stageMaterials[key]
    if material then
        return material
    end
    local entry = Stage3D.palette[name]
    if not entry then
        error(string.format('The palette of the 3D stage has no color "%s".', name), 2)
    end
    local base = m.color(entry.color)
    if options.opacity then
        base = {r = base.r, g = base.g, b = base.b, a = options.opacity}
    end
    local alphaMode = options.alphaMode or (base.a < 1 and 'blend' or 'opaque')
    local settings = {baseColor = base, roughness = entry.roughness, metallic = entry.metallic or 0, alphaMode = alphaMode, doubleSided = options.doubleSided or false}
    if options.emissive then
        settings.emissiveColor = {r = base.r, g = base.g, b = base.b, a = 1}
        settings.emissiveStrength = options.emissive
    end
    if name == 'ground' then
        settings.shader = assets.shader('shaders/stage-ground.shader')
    end
    material = graphics3d.newMaterial(settings)
    if name == 'ground' then
        local light = base:linear()
        material:set('ground_color', {light.r, light.g, light.b, 1})
    end
    self.stageMaterials[key] = material
    return material
end

-- Names a point of the world with a label beside what it names, a part of the subject or a node that the test shows with its data. The table `options` takes the `text`, rich text that may wrap, either the point `at` or the `node` whose origin it names and with which it hides, the `around`, the box of what it names in the world, which the label stays off, the `box` around the point that it stays off, which moves with a node, or else the `size`, the radius in meters around the point that it stays off, a small one by default, the `side` it tries first, `'right'` by default, the `pane`, and `scaleDistance`, the distance in meters at which it keeps its size. Every label of the stage, the names of the handles among them, goes through one layout, which sets each label beside what it names, joined to it by a leader line, inside the free part of the view and off every other label and every point that another label names, so a label never covers what it names or another label, on a wide window and on the short view of a phone alike. Returns the label, whose text `setLabel` changes.
function Stage3D:label(options)
    local pane = options.pane or 1
    return self.stageLabels:add({text = options.text, at = options.at, node = options.node, around = options.around, box = options.box, size = options.size, side = options.side, pane = pane, eye = self:eye(pane), scaleDistance = options.scaleDistance})
end

-- Changes the text of a label.
function Stage3D.setLabel(label, text)
    Labels3D.write(label, text)
end

-- Shows or hides a label.
function Stage3D.showLabel(label, visible)
    Labels3D.show(label, visible)
end

-- Moves the point that a label of a point names, such as a part that the test moves.
function Stage3D.moveLabel(label, at)
    Labels3D.move(label, at)
end

-- Takes a label off the scene for good, such as the label of a node that the test destroys.
function Stage3D:removeLabel(label)
    self.stageLabels:remove(label)
end

-- The rectangle of the screen that the eight corners of a box cover in a pane, or `nil` when a corner lies behind the camera.
function Stage3D:screenBox(box, pane)
    return Labels3D.screenBox(self:eye(pane), box)
end

-- Sets every label of each pane beside what it names as the camera sees it now, inside the free part of the pane, with the markers, the gizmo and the names of the handles where the handles stand now.
function Stage3D:placeLabels()
    self.input:follow()
    for index, pane in ipairs(self.orbit.panes) do
        if pane.free then
            self.stageLabels:place(index, pane.free)
        end
    end
end

-- Shows the legend of the scene in the band over the first pane: a list of pairs of a name of the palette, or a color of the test written as `'#AARRGGBB'`, and a word, such as `{{'accent', 'Picked'}, {'#FF59E6FF', 'Beam'}}`, each a chip with the swatch of its color, so nothing that the legend says lies over the subject.
function Stage3D:legend(items)
    self.stageLegend = items
    self:needBand()
end

-- Titles a pane in its band with a neutral name, such as one of two settings that the panes show side by side.
function Stage3D:title(pane, text)
    self.stageTitles[pane] = text
    self:needBand()
end

-- The panes take the band over their views once something lives in it.
function Stage3D:needBand()
    if self.orbit.caption == 0 then
        self.orbit.caption = Stage3D.caption
        self.orbit.arranged = nil
    end
end

-- Mounts the frame with the play area as the first focus, and loads the actions of the stage, the orbit view and the test. The table `options` takes what `Test:frame` takes and `actions`, the actions of the test, `move = false` for a test whose own actions take the directions, such as one that drives a character, `act`, the sentence of what the action does, which the hint names, and `orbit`, the options of `OrbitView.actions`. The overlays of the options, which need an `id`, leave the part of the view they cover out of the framing while they show, so a touch control with `touchOnly` counts only while the last input came from a touch screen. A test with handles or an action gets the stepper `Move` at the top of its panel.
function Stage3D:frame(options)
    options.play = true
    local stageInput = self.input
    stageInput.moves = options.move ~= false
    stageInput.acts = options.act ~= nil
    stageInput.moving = stageInput.acts and 'aim' or 'camera'
    stageInput.picks = stageInput.moves and (#stageInput.handles > 0 or stageInput.acts)
    local controls = {}
    if stageInput.picks then
        controls[1] = ui.formField{label = 'Move', ui.stepper{id = 'stageMoving', items = stageInput:moveItems(), selected = stageInput.moving, wrap = true, onChange = function(event) stageInput:pick(event.selected) end}}
    end
    for _, control in ipairs(options.controls or {}) do
        controls[#controls + 1] = control
    end
    for _, node in ipairs(options.overlay or {}) do
        if not node.id then
            error(string.format('The test %s hands the 3D stage an overlay without an "id". Give every overlay an id, so the camera frames the subject clear of it.', self.entry.code), 2)
        end
        self.stageOverlays[#self.stageOverlays + 1] = {id = node.id, touchOnly = node.touchOnly == true}
    end
    options.controls = #controls > 0 and controls or nil
    options.hint = self:hint(options)
    options.actions = Test.joinActions(Test.joinActions(stageInput.moves and StageInput.actions, options.actions), OrbitView.actions(options.orbit))
    Stage3D.super.frame(self, options)
end

-- The hint of the test followed by how the device that opened the test, a gamepad or any other, acts on the scene.
function Stage3D:hint(options)
    local parts = {options.hint}
    if input.lastDevice() == 'gamepad' and self.input.moves then
        if #self.input.handles > 0 then
            parts[#parts + 1] = 'The shoulder buttons pick a marker, the left stick moves what it marks, and the east button lets it go.'
        end
        if options.act then
            parts[#parts + 1] = options.act .. ' with the south button at the aim cursor, which the left stick moves.'
        end
        parts[#parts + 1] = 'The right stick turns the view, the triggers zoom, and a press of the right stick frames it again.'
        return table.concat(parts, ' ')
    end
    if #self.input.handles > 0 then
        parts[#parts + 1] = 'Tap a marker to select it and drag it or its arrows, or pick it under Move and steer it, to move what it marks, and tap elsewhere or press Back to let it go.'
    end
    if options.act then
        parts[#parts + 1] = options.act .. ' with a tap or at the aim cursor.'
    end
    parts[#parts + 1] = 'Drag to turn the view, pinch or scroll to zoom, and press F or double tap to frame it again.'
    return table.concat(parts, ' ')
end

-- Adds a handle that the person selects and drags through the world, shown as a marker that glows in its color and keeps its size on the screen. The table `options` takes the `id` and the `text` of the handle, `get`, a function that returns where it stands, and `set`, a function that moves it there, the `color` of its marker, the index of its `pane`, the first by default, the `size`, the radius in meters of what it marks, which its name keeps clear of, and how it moves: `'ground'` across the level it stands at, `'wall'` up and across a wall that faces the camera, or `'sky'` around the point `center` at its distance, as the sun moves around the scene. The optional `box` keeps it inside a box of the world.
function Stage3D:addHandle(options)
    return self.input:addHandle(options)
end

-- The camera of the pane of the index.
function Stage3D:eye(pane)
    return self.orbit.panes[pane or 1].eye
end

-- Changes the keys of the post chain of the camera that `changes` names, such as its effects, and keeps the others, such as the tone mapping of the stage, since a camera reads and writes its post chain as one table.
function Stage3D.changePost(camera, changes)
    local post = camera.post
    for key, value in pairs(changes) do
        post[key] = value
    end
    camera.post = post
end

-- Tells whether a view of this test drew, from the first update after the frame that drew it. A test that checks what a view leaves behind, such as the levels it drew or what a ray meets, waits for it, since the statistics count the views of the last frame, which in the first update of a test are those of the scene before it.
function Stage3D:hasDrawn()
    self.stageDrawn = self.stageDrawn or (self.stageRendered and graphics3d.stats().views > 0) or false
    return self.stageDrawn
end

-- The render world of the pane of the index.
function Stage3D:renderWorld(pane)
    return self.orbit.panes[pane or 1].world
end

-- The world of nodes of the pane of the index, which holds its render world, so its trees show their meshes in the pane and its physics world steps what the pane shows. The stage holds it until the test unloads.
function Stage3D:nodesWorld(pane)
    return self.orbit.panes[pane or 1].place
end

-- Follows the origin of the world of the panes, which moved by the `DVec3` `offset`, so the cameras, the subject, the handles and the labels keep their places in the world. A test that moves the origin of the tree of its nodes calls it from its listener of `originShifted`, and its handles then return and take positions around the new origin.
function Stage3D:shiftOrigin(offset)
    self.orbit:shiftOrigin(offset)
    self.subjectBounds = self.orbit.bounds
    self.input:shiftOrigin(offset)
    self.stageLabels:shiftOrigin(offset)
    if self.stage then
        self:placeLabels()
    end
end

-- Back first lets go of what the person drags, presses or holds on the stage, such as a grabbed body, and leaves the test only when nothing is held.
function Stage3D:cancel()
    if self.input:release() then
        return
    end
    Stage3D.super.cancel(self)
end

function Stage3D:isTouring()
    return self.input:isTouring() or self:hasPendingSteps()
end

-- Tells whether the test still plays steps of its own that the automatic run waits for, such as a vehicle that drives to the far end and back by itself. Tests that play such steps override it.
function Stage3D:hasPendingSteps()
    return false
end

-- Called with the ray of the world and the pane where the person acts: a tap of the play area, or the action button at the aim cursor. Tests that act override it.
function Stage3D:act(ray, pane)
end

-- Called while the person holds the action button over the aim cursor, with the phase `began` at the start, which a test answers with `true` when it takes the hold, such as to grab a body, then with `moved` and the ray in every frame while the directions carry the held thing, and once with `ended`. Tests that grab override it.
function Stage3D:hold(ray, pane, phase)
    return false
end

-- Called when a press of the mouse or a finger starts over the play area, with the ray, the pane, the phase and the point of the screen, which a test answers with `true` when it takes the press, such as to grab a body, and then with `moved` as the press moves and once more with `ended` at its end. A press on a handle drags the handle before a test sees it.
function Stage3D:press(ray, pane, phase, x, y)
    return false
end

-- The ray of the world under a point of the screen, and the pane it lies in.
function Stage3D:rayAt(x, y)
    for index, pane in ipairs(self.orbit.panes) do
        if pane.view and pane.view:contains({x, y}) then
            return pane.eye:ray(x, y), index
        end
    end
    return self:eye(1):ray(x, y), 1
end

-- The rectangles of the screen that the overlays of the test cover now. A touch control with `touchOnly` hides while the last input came from another device, and its node keeps the rectangle where it last drew, so it covers nothing then.
function Stage3D:covers()
    local covers = {}
    local touching = input.lastDevice() == 'touch'
    for _, overlay in ipairs(self.stageOverlays) do
        local rect = (touching or not overlay.touchOnly) and self.gui:bounds(overlay.id)
        if rect then
            covers[#covers + 1] = rect
        end
    end
    return covers
end

-- Follows the play area, the presses and the devices, places the labels and checks the framing. Tests call it first from their own update.
function Stage3D:update(dt)
    Stage3D.super.update(self, dt)
    if not self.stage then
        return
    end
    self.orbit:update(dt, self.stage, self:covers())
    if self.orbit.doubleTapped and not self.input:handleAt(self.orbit.tapX, self.orbit.tapY) then
        self.orbit:frameAgain()
    end
    self.input:update(dt)
    self:placeLabels()
    self:checkFraming()
end

-- Settles, once the camera framed the subject in the free part of the first pane and stands still there, whether every corner of its box shows inside that part with the subject at 65 to 85 percent of its larger side, whether every label found a place clear of the others and whether every handle that stands where the test put it shows its whole marker, so a run of every test fails on a scene whose subject leaves the view or hides under an overlay, whose labels crowd it or whose handles start out of sight.
function Stage3D:checkFraming()
    local orbit = self.orbit
    if not self.subjectBounds or orbit.framings == self.stageFramings or orbit:isGliding() then
        return
    end
    for index = 1, #orbit.panes do
        if not self.stageLabels:isMeasured(index) then
            return
        end
    end
    self.stageFramings = orbit.framings
    self.results = self.results or Results(self.entry.code)
    local crowded = false
    for index = 1, #orbit.panes do
        crowded = crowded or self.stageLabels:isCrowded(index)
    end
    self.results:set('stageLabels', crowded and 'fail' or 'pass', 'The labels stand clear of each other', crowded and 'A label found no place beside what it names that no other label takes.' or 'Every label stands beside what it names, clear of the others.')
    local hidden = self.input:hiddenHandles()
    self.results:set('stageHandles', #hidden > 0 and 'fail' or 'pass', 'The handles show whole', #hidden > 0 and string.format('The marker of the handle %s leaves the free view.', table.concat(hidden, ', ')) or 'Every handle shows its whole marker in the free view.')
    local free = orbit.panes[1].free
    local covered = self:screenBox(self.subjectBounds, 1)
    local name = 'The camera frames the subject'
    if not covered or not free then
        self.results:set('stageFraming', 'fail', name, 'A corner of the subject lies behind the camera.')
        return
    end
    local slack = 1
    local inside = covered.x >= free.x - slack and covered.y >= free.y - slack and covered.x + covered.width <= free.x + free.width + slack and covered.y + covered.height <= free.y + free.height + slack
    local share = math.max(covered.width / free.width, covered.height / free.height)
    local fits = inside and share >= Stage3D.leastFill and share <= Stage3D.mostFill
    self.results:set('stageFraming', fits and 'pass' or 'fail', name, string.format('The subject fills %.0f percent of the free view, inside it %s.', share * 100, inside and 'whole' or 'only in part'))
    self:checkHiddenOverlays(free, orbit.panes[1].view)
end

-- Settles, in a test whose overlays are all touch controls with `touchOnly` and while the last input came from another device, whether the camera frames the subject in the whole view, since those controls hide then.
function Stage3D:checkHiddenOverlays(free, view)
    if #self.stageOverlays == 0 or input.lastDevice() == 'touch' then
        return
    end
    for _, overlay in ipairs(self.stageOverlays) do
        if not overlay.touchOnly then
            return
        end
    end
    local whole = free.x == view.x and free.y == view.y and free.width == view.width and free.height == view.height
    self.results:set('stageHiddenOverlays', whole and 'pass' or 'fail', 'Hidden touch controls leave the whole view', string.format('The free view is %.0f by %.0f of %.0f by %.0f.', free.width, free.height, view.width, view.height))
end

-- Draws the worlds through the cameras, then the bands over the panes, the handles, the aim cursor and what the test draws over them in the coordinates of the screen, clipped to the play area, so a handle near its edge never draws over the frame around it.
function Stage3D:render()
    self:drawViews()
    self.stageRendered = self.stage ~= nil
    if not self.area then
        return
    end
    graphics2d.beginScreen({order = 1})
    graphics2d.pushClip(self.stage)
    self:drawBands()
    self.input:draw()
    self:draw(self.area)
end

-- Draws the world of each pane through the camera of the pane, which paints the backdrop behind it. A test whose idea is a camera of its own, such as one that follows a car or a control that the test drives, overrides it, paints the background of the screen with `self.orbit:drawBackdrop(self.stage)` and draws its cameras, made with `OrbitView.newEye` so they keep the conventions of the stage and its backdrop.
function Stage3D:drawViews()
    self.orbit:render(self.stage)
end

-- Draws the title of each pane and the legend in the band over the panes.
function Stage3D:drawBands()
    for index, pane in ipairs(self.orbit.panes) do
        local rect = pane.rect
        if rect and self.orbit.caption > 0 then
            local middle = rect.y + self.orbit.caption / 2
            local x = rect.x + 10
            if self.stageTitles[index] then
                Test.caption(self.stageTitles[index], x, middle, {size = 16, color = Test.ink, anchor = {0, 0.5}, wrap = false, maxWidth = rect.width - 20, minScale = 0.5, layer = 40})
            end
            if index == 1 and self.stageLegend then
                self:drawLegend(rect, middle)
            end
        end
    end
end

-- The colors of a list of names of the palette, such as the tints that the instances of one mesh take, so a test that colors its instances keeps to the palette too.
function Stage3D.paletteColors(names)
    local colors = {}
    for index, name in ipairs(names) do
        colors[index] = m.color(Stage3D.palette[name].color)
    end
    return colors
end

-- The color of a chip of the legend: a color of the test as it is, or the color of a name of the palette.
function Stage3D.legendColor(key)
    if key:sub(1, 1) == '#' then
        return key
    end
    return Stage3D.palette[key].color
end

-- The chips of the legend run from the right edge of the band of the first pane, each a swatch of its color and its word.
function Stage3D:drawLegend(rect, middle)
    local x = rect.x + rect.width - 10
    for index = #self.stageLegend, 1, -1 do
        local item = self.stageLegend[index]
        local word = item[2]
        local width = text.measure(nil, word, {size = 15})
        Test.caption(word, x, middle, {size = 15, color = Test.ink, anchor = {1, 0.5}, wrap = false, layer = 41})
        x = x - width - 8
        graphics2d.drawCircle(x - 6, middle, 6, Stage3D.legendColor(item[1]), {layer = 41})
        x = x - 24
    end
end

return Stage3D
