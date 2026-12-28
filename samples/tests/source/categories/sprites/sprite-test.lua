-- The base of the sprite tests: it preloads the images of the category in the `load` hook while the transition covers the screen, and releases them when the test unloads.
local assets = require('haylen.assets')
local haylen = require('haylen')

local Test = require('harness.test')

local SpriteTest = haylen.class('SpriteTest', Test)

-- The art of the category is smooth, so every image filters linearly.
SpriteTest.textureOptions = {filter = 'linear'}

assets.defineGroups({groups = {sprites = {
    {path = 'sprites/images/', options = SpriteTest.textureOptions},
    {path = 'sprites/sheets/', options = SpriteTest.textureOptions},
    {path = 'sprites/atlases/gems.json', type = 'spriteAtlas2d', options = SpriteTest.textureOptions},
    {path = 'sprites/atlases/slime.json', type = 'spriteAtlas2d', options = SpriteTest.textureOptions},
}}})

function SpriteTest:load(context)
    context:preloadAsync('sprites'):await()
end

function SpriteTest:unload()
    assets.unloadGroup('sprites')
end

function SpriteTest.texture(path)
    return assets.texture('sprites/' .. path, SpriteTest.textureOptions)
end

function SpriteTest.atlas(path)
    return assets.load('sprites/' .. path, 'spriteAtlas2d', SpriteTest.textureOptions)
end

return SpriteTest
