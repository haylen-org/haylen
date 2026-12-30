-- The base of the sprite tests: it preloads the images of the category in the `load` hook while the transition covers the screen, and releases them when the test unloads.
local assets = require('haylen.assets')
local haylen = require('haylen')

local Test = require('harness.test')

local SpriteTest = haylen.class('SpriteTest', Test)

-- The art of the category is smooth, so every image filters linearly.

assets.defineGroups({groups = {sprites = {
    {path = 'sprites/images/'},
    {path = 'sprites/sheets/'},
    {path = 'sprites/atlases/gems.json', type = 'spriteAtlas2d'},
    {path = 'sprites/atlases/slime.json', type = 'spriteAtlas2d'},
}}})

function SpriteTest:load(context)
    context:preloadAsync('sprites'):await()
end

function SpriteTest:unload()
    assets.unloadGroup('sprites')
end

function SpriteTest.texture(path)
    return assets.texture('sprites/' .. path)
end

function SpriteTest.atlas(path)
    return assets.load('sprites/' .. path, 'spriteAtlas2d')
end

return SpriteTest
