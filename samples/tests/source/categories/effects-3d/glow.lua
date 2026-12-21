-- The look that the particles of the category share: a round soft dot whose light adds to what lies behind it, drawn as the copies of one batch of the quad of the particles.
local graphics3d = require('haylen.graphics3d')
local particles3d = require('haylen.particles3d')

local Particles = require('categories.graphics-3d.particles')

local glow = {}

-- Adds the instance that draws the particles of an emitter to the world, with a material of the particle surface shader that brightens its texture by the strength and adds all of its light.
function glow.add(world, strength)
    local material = graphics3d.newMaterial({shader = graphics3d.surfaceShader('particle'), alphaMode = 'blend'})
    material:set('particle_color', {strength, strength, strength, 1})
    material:set('particle_texture', Particles.blob(32, 0))
    material:set('particle_settings', {1, 0, 0, 0})
    return world:add({mesh = particles3d.newQuadMesh(), materials = {material}})
end

return glow
