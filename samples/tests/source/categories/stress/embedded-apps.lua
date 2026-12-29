-- Embedded apps: up to sixteen small apps run inside the project next to each other, each with an engine, a Lua state and a GUI of its own, and the panel starts all of them again and tells what the runs that ended left behind, which is nothing.
local embedded = require('haylen.embedded')
local haylen = require('haylen')
local storage = require('haylen.storage')
local ui = require('haylen.ui')

local Readout = require('categories.stress.readout')
local Test = require('harness.test')
local Tour = require('categories.stress.tour')

local EmbeddedApps = haylen.class('EmbeddedApps', Test)

EmbeddedApps.folder = 'embedded-apps'
EmbeddedApps.counts = {{id = '1', text = '1'}, {id = '4', text = '4'}, {id = '9', text = '9'}, {id = '16', text = '16'}}
EmbeddedApps.startCount = 4
EmbeddedApps.manifest = {name = 'Small App', identifier = 'com.haylen.app.small', design = {width = 320, height = 180, scaling = 'fit'}, clearColor = '#FF14324A'}
EmbeddedApps.main = [[
local graphics2d = require('haylen.graphics2d')
local ui = require('haylen.ui')

-- Forty balls go around behind a GUI whose bar fills again and again.
local App = {seconds = 0}

App.gui = ui.mount(ui.column{align = 'center', gap = 12,
    ui.label{text = 'A small app', font = 'title'},
    ui.progress{id = 'bar', width = 200, value = 0},
})

function update(dt)
    App.seconds = App.seconds + dt
    App.gui:set('bar', {value = App.seconds % 1})
end

function render()
    graphics2d.beginScreen()
    for index = 1, 40 do
        local angle = App.seconds + index * 0.157
        graphics2d.drawCircle(160 + math.cos(angle) * 140, 90 + math.sin(angle * 2) * 70, 6, index % 2 == 0 and '#FFE8A33D' or '#FF7BC67B')
    end
end
]]

EmbeddedApps.code = [[
local app = embedded.newRuntime(path, {width = 320, height = 180, owner = self})
app:start()
ui.runtimeView{runtime = app.id, fit = 'contain', grow = 1}
app:stop()
print(#app.leaks)  -- What the run that ended left behind.]]

function EmbeddedApps:enter()
    self.apps = {}
    self.starts = 0
    self.left = 0
    storage.writeJson(EmbeddedApps.folder .. '/haylen.json', EmbeddedApps.manifest)
    storage.writeText(EmbeddedApps.folder .. '/source/main.lua', EmbeddedApps.main)
    self.readout = Readout(self, {
        {id = 'apps', label = 'Apps running'},
        {id = 'starts', label = 'Apps started'},
        {id = 'left', label = 'Objects left behind'},
    })
    self:frame{
        hint = 'The panel changes how many apps run and starts all of them again.',
        content = {ui.grid{id = 'views', columns = 2, gap = 12, grow = 1, align = 'stretch'}},
        fixed = true,
        controls = {
            self.readout.node,
            ui.divider{},
            ui.label{text = 'Embedded apps', font = 'caption', color = 'textMuted'},
            ui.segmentedControl{id = 'count', accessibilityLabel = 'Embedded apps', items = EmbeddedApps.counts, selected = tostring(EmbeddedApps.startCount), onChange = function(event) self:show(tonumber(event.selected)) end},
            ui.button{id = 'restart', text = 'Start them again', onClick = function() self:restart() end},
        },
        focus = 'count',
    }
    self:show(EmbeddedApps.startCount)
    if Tour.wanted(self) then
        Tour(self, {
            self:step(function() end),
            self:step(function() self:show(16) end),
            self:step(function() self:restart() end),
            self:step(function() self:show(1) end),
            self:step(function() self:show(9) end),
        })
    end
end

-- Returns a step of the tour that makes a change and describes the load after it.
function EmbeddedApps:step(change)
    return function()
        change()
        return string.format('%d embedded apps after %d starts, %d objects left behind', #self.apps, self.starts, self.left)
    end
end

function EmbeddedApps:start(app)
    app:start()
    self.starts = self.starts + 1
end

-- Stops an app and counts what its run left behind, which the log of the test names.
function EmbeddedApps:stop(app)
    app:stop()
    for _, object in ipairs(app.leaks) do
        self.left = self.left + object.count
        self:log('An app left %d objects of the kind "%s" behind.', object.count, object.name)
    end
end

-- Ends the apps that run and starts `count` new ones, each in a view of a square grid.
function EmbeddedApps:show(count)
    for _, app in ipairs(self.apps) do
        self:stop(app)
        app:destroy()
    end
    self.apps = {}
    local views = {}
    for index = 1, count do
        local app = embedded.newRuntime(storage.root() .. '/' .. EmbeddedApps.folder, {width = 320, height = 180, owner = self})
        self.apps[index] = app
        self:start(app)
        views[index] = ui.runtimeView{runtime = app.id, fit = 'contain', height = 180, focusable = false}
    end
    self.gui:set('views', {columns = math.ceil(math.sqrt(count))})
    self.gui:replaceChildren('views', views)
    self.readout:set('count', 'selected', tostring(count))
end

function EmbeddedApps:restart()
    for _, app in ipairs(self.apps) do
        self:stop(app)
        self:start(app)
    end
end

function EmbeddedApps:update(dt)
    EmbeddedApps.super.update(self, dt)
    if self.readout:update(dt) then
        self.readout:show('apps', Readout.count(#self.apps))
        self.readout:show('starts', Readout.count(self.starts))
        self.readout:show('left', Readout.count(self.left))
    end
end

return EmbeddedApps
