-- The sheets of rain that fall far from the eye in a storm, three rings of wall around the camera, which give back the light of the sky and of the lamps. The drops close to the eye are particles of the effects.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local Rain = haylen.class('Rain')

-- The radius of each sheet in meters, which the shader knows too, the walls of each ring and how many times its radius a ring reaches up and down, past where its drops fade overhead.
Rain.sheets = {7, 15, 32}
Rain.walls = 20
Rain.tall = 4

-- The least light that the rain gives back, in linear light, which keeps it lighter than the night behind it, and the share of the light of the horizon that it adds.
Rain.light = {0.36, 0.42, 0.54}
Rain.sky = 0.9

-- The seconds after which the drops start over, so their time stays fine enough for a phone.
Rain.turn = 600

function Rain:init(world)
    self.material = graphics3d.newMaterial({shader = assets.shader('shaders/rain.shader'), model = 'unlit', alphaMode = 'blend', doubleSided = true, fog = false})
    self.instance = world:add({mesh = Rain.mesh(), materials = {self.material}, castsShadows = false, visible = false})
    self.time = 0
end

function Rain.mesh()
    local mesh = {positions = {}, normals = {}, uv0 = {}, indices = {}}
    for sheet, radius in ipairs(Rain.sheets) do
        for wall = 0, Rain.walls do
            local angle = 2 * math.pi * wall / Rain.walls
            local out = m.vec3(math.cos(angle), 0, math.sin(angle))
            for _, side in ipairs({-1, 1}) do
                local place = #mesh.positions + 1
                mesh.positions[place] = out * radius + m.vec3(0, side * radius * Rain.tall, 0)
                mesh.normals[place] = out * -1
                mesh.uv0[place] = m.vec2(sheet - 1, 0)
            end
            if wall > 0 then
                local last = #mesh.positions
                for _, corner in ipairs({last - 3, last - 2, last, last - 3, last, last - 1}) do
                    mesh.indices[#mesh.indices + 1] = corner
                end
            end
        end
    end
    return graphics3d.newMesh(mesh)
end

-- Lets the rain fall around the eye. The number `storm` is the strength of the storm and `flash` the light of a strike, each from 0 to 1, and `horizon` the color of the sky over the roofs in linear light.
function Rain:update(eye, horizon, storm, flash, dt)
    self.time = (self.time + dt) % Rain.turn
    self.instance.visible = storm > 0.05
    if not self.instance.visible then
        return
    end
    local light, shine = Rain.light, 1 + flash
    self.instance.transform = m.compose(eye)
    self.material:set('rain_light', {(light[1] + horizon.r * Rain.sky) * shine, (light[2] + horizon.g * Rain.sky) * shine, (light[3] + horizon.b * Rain.sky) * shine, storm})
    self.material:set('rain_time', {self.time, 0, 0, 0})
end

return Rain
