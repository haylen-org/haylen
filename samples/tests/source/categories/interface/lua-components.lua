-- Components in Lua: a kind of the app that paints its parts in the look of its style and variants, and a form whose nodes, with the tiles of that kind, bind the fields of one model.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local LuaComponents = haylen.class('LuaComponents', Test)

LuaComponents.code = [[
ui.addComponent('catchTile', {properties = {title = '', value = '', share = 0}, parts = {'bar', 'value'},
    style = {padding = 12, radius = 8, background = 'panel', bar = {background = 'accent', radius = 3}},
    variants = {good = {bar = {background = 'success'}, value = {color = 'successText'}}},
    paint = function(tile, bounds, list)
        list[#list + 1] = {draw = 'text', bounds = top, text = tile.value, font = 'title', part = 'value'}
        list[#list + 1] = {draw = 'box', part = 'bar', bounds = bar}
    end}, {owner = self})
local harbor = ui.newModel({lanterns = true, catch = 0.4, captain = 'Mara', mood = 'calm'})
ui.slider{bind = {value = 'catch'}}
ui.catchTile{title = 'Catch', bind = {share = 'catch', variant = 'mood'}}]]

-- The share of the nets above which the catch of the day is good.
LuaComponents.goal = 0.7

function LuaComponents:enter()
    ui.addComponent('catchTile', {
        properties = {title = '', value = '', share = 0},
        parts = {'bar', 'value'},
        style = {padding = 12, radius = 8, background = 'panel', bar = {background = 'accent', radius = 3}, value = {color = 'text'}},
        variants = {
            good = {bar = {background = 'success'}, value = {color = 'successText'}},
            poor = {bar = {background = 'danger'}, value = {color = 'dangerText'}},
        },
        paint = function(tile, bounds, list)
            LuaComponents.paintTile(tile, bounds, list)
        end,
    }, {owner = self})

    self.harbor = ui.newModel({lanterns = true, catch = 0.4, captain = 'Mara', percent = '40%', mood = 'calm'})
    self.harbor:on('change', function(change)
        self:changed(change)
    end, {owner = self})

    self:frame{
        hint = 'Change the form and every tile follows it. Calm sea writes the model, and the form follows it too.',
        code = LuaComponents.code,
        focus = 'lanterns',
        content = {layout.columns{
            layout.section('Harbor log', {width = 360,
                ui.formField{label = 'Lanterns', ui.toggle{id = 'lanterns', bind = {checked = 'lanterns'}}},
                ui.formField{label = 'Catch of the day', ui.slider{id = 'catch', min = 0, max = 1, bind = {value = 'catch'}}},
                ui.formField{label = 'Captain', ui.textField{id = 'captain', placeholder = 'Name of the captain', bind = {value = 'captain'}}},
                ui.button{id = 'calm', text = 'Calm sea', onClick = function()
                    self:calm()
                end},
            }),
            layout.section('Kind "catchTile"', {grow = 1, ui.row{wrap = true, gap = 16, lineGap = 16,
                ui.catchTile{id = 'catchTile', title = 'Catch', width = layout.grown(220), height = layout.grown(120), bind = {share = 'catch', value = 'percent', variant = 'mood'}},
                ui.catchTile{id = 'captainTile', title = 'Captain', share = 1, width = layout.grown(220), height = layout.grown(120), bind = {value = 'captain'}},
                ui.catchTile{id = 'lanternTile', title = 'Lanterns', value = 'Lit', share = 1, variant = 'good', width = layout.grown(220), height = layout.grown(120)},
            }}),
        }},
    }
    self.gui.model = self.harbor
    self:status('The form and the tiles bind the fields of one model.')
end

-- The fields that follow the catch change in the listener, which runs once the frame ends, so a dragged slider sets them once for each frame.
function LuaComponents:changed(change)
    if change.field == 'catch' then
        self.harbor.fields.percent = math.floor(change.value * 100 + 0.5) .. '%'
        self.harbor.fields.mood = change.value >= LuaComponents.goal and 'good' or (change.value < 0.2 and 'poor' or 'calm')
    elseif change.field == 'lanterns' then
        self:set('lanternTile', {value = change.value and 'Lit' or 'Dark', variant = change.value and 'good' or 'poor'})
    end

    if change.field ~= 'percent' and change.field ~= 'mood' then
        self:status(string.format('The field "%s" of the model is now %s.', change.field, tostring(change.value)))
    end
end

function LuaComponents:calm()
    self.harbor.fields.lanterns = true
    self.harbor.fields.catch = 0.4
    self.harbor.fields.captain = 'Mara'
end

-- The title over the value in the text color of the part `value`, and the bar of the part `bar` along the bottom, as long as the share.
function LuaComponents.paintTile(tile, bounds, list)
    list[#list + 1] = {draw = 'text', bounds = {x = 0, y = 0, width = bounds.width, height = layout.grown(24)}, text = tile.title, font = 'caption'}
    list[#list + 1] = {draw = 'text', bounds = {x = 0, y = layout.grown(28), width = bounds.width, height = layout.grown(52)}, text = tile.value, font = 'title', part = 'value'}
    list[#list + 1] = {draw = 'box', part = 'bar', bounds = {x = 0, y = bounds.height - 8, width = math.max(bounds.width * tile.share, 8), height = 8}}
end

return LuaComponents
