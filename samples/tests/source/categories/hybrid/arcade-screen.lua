-- A 2D game on a screen of the world: an arcade cabinet in 3D whose screen and whose lit sign show canvases of the 2D renderer. Each frame draws the game through a camera of 2D into a render target, whose texture is the base color of the glass, so the picture leans with the screen and shrinks smoothly with the distance. The person moves the basket of the game with the arrows, A and D, the left stick or the remote, or by pressing the glass where the basket should go, and the lever of the cabinet leans with it. The game plays itself until someone does.
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local StarGame = require('categories.hybrid.star-game')

local ArcadeScreen = haylen.class('ArcadeScreen', Stage3D)

ArcadeScreen.bounds = m.box3d({-0.4, 0, -0.38}, {0.4, 1.86, 0.44})
ArcadeScreen.yaw = math.rad(-24)
ArcadeScreen.pitch = math.rad(14)

-- The outline of the cabinet seen from its right side, in meters: how far each corner stands toward the front and how high, from the bottom of the back around the front to its top.
ArcadeScreen.outline = {{-0.36, 0}, {0.3, 0}, {0.3, 0.84}, {0.42, 0.9}, {0.42, 0.98}, {0.14, 1.06}, {0.02, 1.5}, {0.27, 1.56}, {0.27, 1.8}, {0.21, 1.86}, {-0.36, 1.86}}

-- The outline of what stands between the two sides, set back from their front so the sides frame it.
ArcadeScreen.inner = {{-0.34, 0.03}, {0.27, 0.03}, {0.27, 0.86}, {0.39, 0.92}, {0.39, 0.96}, {0.12, 1.04}, {0, 1.52}, {0.24, 1.58}, {0.24, 1.78}, {0.19, 1.83}, {-0.34, 1.83}}
ArcadeScreen.width = 0.62
ArcadeScreen.side = 0.045
ArcadeScreen.bevel = 0.008

-- The size of the glass and of the sign in meters. The picture of the game has the shape of the glass.
ArcadeScreen.glass = m.vec2(0.54, 0.405)
ArcadeScreen.sign = m.vec2(0.56, 0.17)

-- Where the lever stands across the panel and toward its front, its height and the most it leans, and the place and the color of each button beside it.
ArcadeScreen.leverAt = {-0.14, 0.26}
ArcadeScreen.leverHeight = 0.11
ArcadeScreen.leverLean = math.rad(24)
ArcadeScreen.buttons = {{0.06, 0.28, 'bad'}, {0.14, 0.24, 'good'}, {0.22, 0.28, 'accent'}}

ArcadeScreen.sizes = {{id = '80', text = '80 by 60'}, {id = '320', text = '320 by 240'}, {id = '640', text = '640 by 480'}}

ArcadeScreen.actions = {
    {name = 'arcadeMove', type = 'vector', left = {'key:a', 'key:left', 'button:dpadLeft'}, right = {'key:d', 'key:right', 'button:dpadRight'}, up = {'key:w', 'key:up', 'button:dpadUp'}, down = {'key:s', 'key:down', 'button:dpadDown'}, bindings = {'stick:left'}},
}

function ArcadeScreen:enter()
    self.game = StarGame()
    self.pictureCamera = graphics2d.newCamera()
    self.pictureCamera.x, self.pictureCamera.y = StarGame.width / 2, StarGame.height / 2
    self.signCamera = graphics2d.newCamera()
    self.signTarget = graphics.newRenderTarget(560, 170, {filter = 'linear', mipmaps = true})
    self.lean = 0
    self.pointed = nil
    self.glassMaterial = graphics3d.newMaterial({model = 'unlit'})
    self:resizeTarget(320)
    self:look({bounds = ArcadeScreen.bounds, yaw = ArcadeScreen.yaw, pitch = ArcadeScreen.pitch})
    self:ground()
    self:buildCabinet(self:renderWorld())

    self:label({text = 'A canvas of 2D', at = self.glassPlace:apply({ArcadeScreen.glass.x / 2, 0.08, 0}), size = 0.04, side = 'right'})
    self:label({text = 'Another canvas', at = m.vec3(ArcadeScreen.sign.x / 2, 1.68, 0.25), size = 0.04, side = 'right'})
    self:frame({
        hint = 'Catch the falling stars. The arrows, A and D, the left stick and the remote move the basket, and so does a press on the glass. The game is drawn by the 2D renderer into a render target, and the glass shows its texture.',
        code = self:codeText(),
        move = false,
        actions = ArcadeScreen.actions,
        controls = {
            ui.formField{label = 'Pixels of the picture', ui.stepper{id = 'size', items = ArcadeScreen.sizes, selected = '320', loop = true, onChange = function(event) self:pickSize(tonumber(event.selected)) end}},
            ui.button{id = 'again', text = 'Start again', onClick = function() self.game:restart() end},
        },
    })
end

function ArcadeScreen:codeText()
    local width = self.target.width
    return string.format([[
local screen = graphics.newRenderTarget(%d, %d, {filter = '%s', mipmaps = true})
local glass = graphics3d.newMaterial({model = 'unlit', baseColorTexture = screen.texture})
world:add({mesh = quad, materials = {glass}, transform = place})
-- In every frame:
graphics2d.beginTarget(screen, camera, {clear = '#FF141B3C'})
game:draw()]], width, width * 3 / 4, self:pictureFilter())
end

-- A picture of few pixels shows them as squares, and any other blends them.
function ArcadeScreen:pictureFilter()
    return self.pixels == 80 and 'nearest' or 'linear'
end

function ArcadeScreen:pickSize(pixels)
    self:resizeTarget(pixels)
    self:setCode(self:codeText())
end

-- A new size of the picture makes a new render target, which the material of the glass takes in place of the one before it.
function ArcadeScreen:resizeTarget(pixels)
    self.pixels = pixels
    self.target = graphics.newRenderTarget(pixels, pixels * 3 // 4, {filter = self:pictureFilter(), mipmaps = true})
    self.pictureCamera.zoom = {pixels / StarGame.width, pixels / StarGame.width}
    self.glassMaterial.baseColorTexture = self.target.texture
end

-- An outline of the cabinet pushed across its width, turned so the front of the outline faces `+z` and its right end lies at `right`.
function ArcadeScreen.extruded(outline, width, right)
    local points = {}
    for index, point in ipairs(outline) do
        points[index] = m.vec2(point[1], point[2])
    end
    local data = graphics3d.primitives.extrude({points}, {depth = width - 2 * ArcadeScreen.bevel, bevelThickness = ArcadeScreen.bevel, bevelSize = ArcadeScreen.bevel})
    return graphics3d.newMesh(data), m.compose({right - ArcadeScreen.bevel, 0, 0}, m.fromAxisAngle(m.up(), -math.pi / 2))
end

function ArcadeScreen:buildCabinet(world)
    local half = ArcadeScreen.width / 2
    local inner, innerPlace = ArcadeScreen.extruded(ArcadeScreen.inner, ArcadeScreen.width, half)
    world:add({mesh = inner, materials = {self:material('rubber')}, transform = innerPlace})
    for _, right in ipairs({half + ArcadeScreen.side, -half}) do
        local side, sidePlace = ArcadeScreen.extruded(ArcadeScreen.outline, ArcadeScreen.side, right)
        world:add({mesh = side, materials = {self:material('soft')}, transform = sidePlace})
    end

    self:buildScreen(world)
    self:buildPanel(world)
end

-- The glass leans back with the face between the panel and the sign, inside a frame, and the sign stands upright over it.
function ArcadeScreen:buildScreen(world)
    local low, high = ArcadeScreen.inner[6], ArcadeScreen.inner[7]
    local lean = math.atan(low[1] - high[1], high[2] - low[2])
    local turn = m.fromAxisAngle(m.vec3(1, 0, 0), -lean)
    local middle = m.vec3(0, (low[2] + high[2]) / 2, (low[1] + high[1]) / 2)
    local front = turn:rotate(m.vec3(0, 0, 1))
    local glass = ArcadeScreen.glass
    local frame = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(glass.x + 0.05, glass.y + 0.05, 0.03), radius = 0.012, segments = 4}))
    world:add({mesh = frame, materials = {self:material('scenery')}, transform = m.compose(middle, turn)})
    self.glassPlace = m.compose(middle + front * 0.0165, turn)
    world:add({mesh = graphics3d.newMesh(graphics3d.primitives.quad({size = glass})), materials = {self.glassMaterial}, transform = self.glassPlace, castsShadows = false})

    local sign = ArcadeScreen.sign
    local lit = graphics3d.newMaterial({model = 'unlit', baseColorTexture = self.signTarget.texture})
    local panel = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = m.vec3(sign.x + 0.03, sign.y + 0.03, 0.02), radius = 0.008, segments = 4}))
    world:add({mesh = panel, materials = {self:material('scenery')}, transform = m.compose({0, 1.68, 0.243})})
    world:add({mesh = graphics3d.newMesh(graphics3d.primitives.quad({size = sign})), materials = {lit}, transform = m.compose({0, 1.68, 0.2545}), castsShadows = false})
end

-- The place of something that stands on the panel, whose top slopes down toward the person, across the panel and toward its front.
function ArcadeScreen.panelPlace(x, z)
    local front, back = ArcadeScreen.inner[5], ArcadeScreen.inner[6]
    local slope = math.atan(back[2] - front[2], front[1] - back[1])
    return m.vec3(x, front[2] + (front[1] - z) * math.tan(slope), z), m.fromAxisAngle(m.vec3(1, 0, 0), slope)
end

-- The lever stands on a disc and leans around its foot, and three round buttons stand beside it.
function ArcadeScreen:buildPanel(world)
    local foot, turn = ArcadeScreen.panelPlace(table.unpack(ArcadeScreen.leverAt))
    local disc = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.035, bottomRadius = 0.042, height = 0.03}))
    world:add({mesh = disc, materials = {self:material('metal')}, transform = m.compose(foot, turn)})
    local rod = graphics3d.primitives.cylinder({topRadius = 0.008, bottomRadius = 0.008, height = ArcadeScreen.leverHeight})
    self.rod = world:add({mesh = graphics3d.newMesh(rod), materials = {self:material('metal')}})
    self.knob = world:add({mesh = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.026, widthSegments = 32, heightSegments = 16})), materials = {self:material('bad')}})
    self:placeLever()

    local button = graphics3d.newMesh(graphics3d.primitives.cylinder({topRadius = 0.022, bottomRadius = 0.026, height = 0.036}))
    for _, spot in ipairs(ArcadeScreen.buttons) do
        world:add({mesh = button, materials = {self:material(spot[3])}, transform = m.compose(ArcadeScreen.panelPlace(spot[1], spot[2]))})
    end
end

function ArcadeScreen:placeLever()
    local foot, slope = ArcadeScreen.panelPlace(table.unpack(ArcadeScreen.leverAt))
    local turn = slope * m.fromAxisAngle(m.vec3(0, 0, 1), -self.lean * ArcadeScreen.leverLean)
    self.rod.transform = m.compose(foot + turn:rotate(m.vec3(0, ArcadeScreen.leverHeight / 2, 0)), turn)
    self.knob.transform = m.compose(foot + turn:rotate(m.vec3(0, ArcadeScreen.leverHeight, 0)))
end

-- A press on the glass sends the basket under it, wherever the camera stands, and a press beside the glass turns the camera.
function ArcadeScreen:press(ray, _, phase)
    if phase == 'ended' then
        self.pointed = nil
        return true
    end
    local place = self:findGlass(ray)
    if phase == 'began' and not place then
        return false
    end
    self.pointed = place or self.pointed
    return true
end

-- Where a ray meets the glass, from 0 at its left edge to 1 at its right one, or nothing for a ray that misses it.
function ArcadeScreen:findGlass(ray)
    local back = self.glassPlace:inverse()
    local from = back:apply(ray.origin)
    local along = back:apply(ray.origin + ray.direction) - from
    if along.z >= 0 or from.z <= 0 then
        return nil
    end
    local hit = from + along * (from.z / -along.z)
    local glass = ArcadeScreen.glass
    if math.abs(hit.x) > glass.x / 2 or math.abs(hit.y) > glass.y / 2 then
        return nil
    end
    return hit.x / glass.x + 0.5
end

function ArcadeScreen:update(dt)
    ArcadeScreen.super.update(self, dt)
    local steer = input.vector('arcadeMove')
    self.game:update(dt, steer, self.pointed)
    self.lean = m.lerp(self.lean, self.game:steering(), 1 - math.exp(-14 * dt))
    self:placeLever()
    local caught = self.game.caught == 1 and '1 star caught' or string.format('%d stars caught', self.game.caught)
    self:status(string.format('%s, %d missed, on a picture of %d by %d pixels', caught, self.game.missed, self.target.width, self.target.height))
end

-- The canvases of the game and of the sign draw into their targets before any view of 3D draws, so the glass shows the game as this frame left it.
function ArcadeScreen:drawViews()
    graphics2d.beginTarget(self.target, self.pictureCamera, {clear = StarGame.night})
    self.game:draw()
    graphics2d.beginTarget(self.signTarget, self.signCamera, {clear = '#FF2B1F5C'})
    StarGame.drawSign(560, 170)
    ArcadeScreen.super.drawViews(self)
end

return ArcadeScreen
