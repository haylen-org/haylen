-- Tuning values of the quest. Sizes are design units, speeds are units per second and times are seconds.
return {
    -- Design units per unit of the art, whose sizes count in these units, and the pixels the painted art holds in each of them, so it draws at "pixel / detail". The hero is painted finer than the rest.
    pixel = 3,
    detail = 4,
    heroDetail = 8,
    groundHeight = 36,

    hero = {health = 10, speed = 70, reach = 58, attackInterval = 0.75, restTime = 3, marginLeft = 90, marginRight = 40},

    enemies = {
        slime = {health = 3, damage = 1, speed = 34, interval = 1.3, coins = 2, width = 48, height = 36, burst = 'goo'},
        mushroom = {health = 7, damage = 2, speed = 22, interval = 1.6, coins = 4, width = 48, height = 42, burst = 'spores'},
    },

    spawn = {firstDelay = 1, minDelay = 1.5, maxDelay = 3.5, minAhead = 240, maxAhead = 440, alive = 3, mushroomFrom = 5, mushroomChance = 0.35},

    shop = {sword = 5, potion = 4, heal = 5},

    -- The size of the window mode in desktop points, and a smaller design size that draws the quest larger in it.
    window = {width = 1280, height = 400, designWidth = 1024, designHeight = 320},

    -- A page has no desktop for the window to sit on, so the window mode shows as a framed window of its shape in the middle of the page, this far from its edges, with this border and rounding, over a dark backdrop.
    page = {margin = 48, border = 4, radius = 18, backdropTop = '#FF1B2033', backdropBottom = '#FF0E111C', frame = '#FF1E1B33', shadow = '#99000000'},

    layer = {backdrop = 0, ground = 1, props = 2, enemies = 3, hero = 4, coins = 5, effects = 6, text = 7},
}
