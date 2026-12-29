# 💾 A game that saves and loads

A click collects a coin at a place. The game saves itself every ten seconds and when it closes, and goes on from there at the next start. The key R starts it over.

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')
local storage = require('haylen.storage')
local timer = require('haylen.timer')

input.loadActions({actions = {{name = 'restart', type = 'button', bindings = {'key:r', 'button:north'}}}})

local Game = {slot = 'autosave'}

function Game:enter()
    -- The state is plain data: numbers, texts, booleans and tables of them.
    self.state = storage.readSlot(self.slot) or {coins = 0, places = {}}
    timer.every(10, function() self:save() end, {owner = self})
end

function Game:save()
    -- The last table is a summary, which a load menu shows without reading the whole save.
    storage.writeSlot(self.slot, self.state, {summary = {coins = self.state.coins}})
end

function Game:update(dt)
    if input.pressed('restart') then
        storage.removeSlot(self.slot)
        self.state = {coins = 0, places = {}}
    elseif input.mousePressed('left') then
        local x, y = input.mousePosition()
        self.state.coins = self.state.coins + 1
        table.insert(self.state.places, {x = x, y = y})
    end
end

function Game:exit()
    self:save()
end

function Game:render()
    graphics2d.beginScreen()
    for _, place in ipairs(self.state.places) do
        graphics2d.drawCircle(place.x, place.y, 24, '#F2D23A')
    end
    graphics2d.drawText(nil, 'Coins: ' .. self.state.coins, 60, 60, {size = 48})
end

scene.push(Game)
```

- A save holds no engine value, such as a sprite, a body or a `Vec2`. Save the numbers `x` and `y` instead.
- The function `storage.listSlots` lists every save with its summary and its time, for a menu of saves.
- A choice of the player, such as the volume, belongs in [the preferences](settings.md).

Read more in the [storage guide](../core/storage.md) and the [reference of `haylen.storage`](../lua-api/storage.md#save-slots).
