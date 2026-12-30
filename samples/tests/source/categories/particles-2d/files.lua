-- Effect files: every `.particles2d` file in `content/particles-2d/effects` is a JSON emitter that `assets.load` reads as a `ParticleEffect2D`, the template of new emitters, shown by its name with the file it comes from.
local assets = require('haylen.assets')
local haylen = require('haylen')
local particles2d = require('haylen.particles2d')
local ui = require('haylen.ui')

local Campfire = require('categories.particles-2d.campfire')
local ParticleTest = require('categories.particles-2d.particle-test')
local code = require('harness.code')

local Files = haylen.class('Files', ParticleTest)

Files.code = [[
for _, path in ipairs(assets.list('particles-2d/effects')) do
    if assets.typeForPath(path) == 'particles2d' then paths[#paths + 1] = path end
end
local effect = assets.load('%s')  -- A ParticleEffect.
local emitter = particles2d.newEmitter(effect)
log.info(effect.texturePath, effect.config.rate, effect.config.lifetime[1])]]

Files.ground = 330
-- Effects that burn on the ground stay on the floor under the cursor, in the wood of the painted campfire, each with the size of its flames as they start.
Files.grounded = {['particles-2d/effects/campfire.particles2d'] = 195}

-- The name of an effect from its file name, such as "Campfire" for "campfire.particles2d".
function Files.title(path)
    local name = path:match('([^/]+)%.particles2d$')
    return name:sub(1, 1):upper() .. name:sub(2):gsub('%-', ' ')
end

function Files:init(entry)
    Files.super.init(self, entry)
    self.paths = {}
    for _, path in ipairs(assets.list('particles-2d/effects')) do
        if assets.typeForPath(path) == 'particles2d' then
            self.paths[#self.paths + 1] = path
        end
    end
    self.wood = Campfire('logs', 270)
    self:choose(self.paths[1])
    self.pointer.origin = {0.5, 0.72}
end

function Files:choose(path)
    self.path = path
    self.effect = assets.load(path)
    self.emitter = particles2d.newEmitter(self.effect)
    self.codeSource = string.format(Files.code, path)
    if self.gui then
        self:set('code', {text = code.markup(self.codeSource)})
    end
end

function Files:enter()
    local items = {}
    for index, path in ipairs(self.paths) do
        items[index] = {id = path, text = Files.title(path)}
    end
    self:frame{
        hint = 'Pick an effect of the folder "particles-2d/effects". The emitter follows the cursor, and the campfire follows it along the floor: move it with the mouse, a finger, the arrows, WASD or a stick.',
        code = self.codeSource,
        cursor = true,
        controls = {
            ui.formField{label = 'Effect file', ui.radioGroup{id = 'file', items = items, selected = self.path, onChange = function(event)
                self:choose(event.selected)
            end}},
            ui.button{id = 'restart', text = 'Restart', onClick = function()
                self.emitter:restart()
            end},
        },
    }
end

function Files:update(dt)
    Files.super.update(self, dt)
    local grounded = Files.grounded[self.path]
    if grounded then
        self.emitter.position = {self.wood:stand(self.cursorX, Files.ground + 12, grounded)}
    else
        self.emitter.position = {self.cursorX, self.cursorY}
    end
    self.emitter:update(dt)
    self:report('%s from "%s" holds %d particles.', Files.title(self.path), self.path:match('[^/]+$'), self.emitter.count)
end

function Files:draw(area)
    ParticleTest.backdrop({0.06, 0.07, 0.14}, {0.16, 0.12, 0.2})
    ParticleTest.paveFloor('stone', Files.ground, 150, '#FF7A7488')
    local grounded = Files.grounded[self.path]
    if grounded then
        self.wood:drawBack(1)
    end
    self.emitter:draw()
    if grounded then
        self.wood:drawFront(2)
    end
end

return Files
