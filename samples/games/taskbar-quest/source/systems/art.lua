-- The textures and frame animations of the quest, cut from the atlases `content/images/hero.json` of the hero and `content/images/quest.json` of everything else, which load with the linear filter because the art is painted in high definition.
local assets = require('haylen.assets')

local art = {}

-- The animations of the hero, which are the tags of its atlas.
art.heroClips = {'idle', 'walk', 'attack', 'hurt', 'fall', 'rest', 'rise'}

function art.loadHero()
    local atlas = assets.load('images/hero.json', 'spriteAtlas2d', {filter = 'linear'})
    local clips = {}
    for _, name in ipairs(art.heroClips) do
        clips[name] = atlas:animation(name)
    end
    return {texture = atlas.texture, clips = clips}
end

function art.load()
    local atlas = assets.load('images/quest.json', 'spriteAtlas2d', {filter = 'linear'})
    local texture = atlas.texture
    return {
        texture = texture,
        hero = art.loadHero(),
        slime = {texture = texture, move = atlas:animation('slime move'), hurt = atlas:animation('slime hurt')},
        mushroom = {texture = texture, move = atlas:animation('mushroom move'), hurt = atlas:animation('mushroom hurt')},
        coin = {texture = texture, spin = atlas:animation('coin spin')},
        decorations = {texture = texture, all = atlas:animation('decorations')},
        ground = atlas:source('ground'),
        grip = atlas:source('grip'),
        cloud = atlas:source('cloud'),
        dot = atlas:source('dot'),
    }
end

return art
