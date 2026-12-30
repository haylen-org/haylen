-- The base of the animation tests: it preloads the art of the category, the fighter, its training dummy, the puppet, the walker and the scenery they stand in, in the `load` hook while the transition covers the screen and releases it when the test unloads.
local assets = require('haylen.assets')
local haylen = require('haylen')

local Test = require('harness.test')

local AnimationTest = haylen.class('AnimationTest', Test)

AnimationTest.mipmapped = {mipmaps = true}

assets.defineGroups({groups = {animation = {
    {path = 'animation-2d/fighter.json', type = 'spriteAtlas2d'},
    {path = 'animation-2d/fighter.json', type = 'spriteAtlas2d', options = AnimationTest.mipmapped},
    {path = 'animation-2d/dummy.png'},
    {path = 'animation-2d/puppet.skeleton2d'},
    {path = 'animation-2d/puppet.skeleton2d', type = 'json'},
    {path = 'sprites/sheets/walker.png'},
    {path = 'camera-2d/clouds.png'},
    {path = 'camera-2d/hills.png'},
    {path = 'camera-2d/ground.png'},
    {path = 'tiled/tiles/terrain.png'},
}}})

function AnimationTest:load(context)
    context:preloadAsync('animation'):await()
end

function AnimationTest:unload()
    assets.unloadGroup('animation')
end

function AnimationTest.atlas()
    return assets.load('animation-2d/fighter.json', 'spriteAtlas2d')
end

return AnimationTest
