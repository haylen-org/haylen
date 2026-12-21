-- The base of the tests of the standard modules: a test runs its lesson in a task of its scene, shows the Lua code of the lesson in the code card and its checks as cards under a button that runs the lesson again, with the nodes its `showcase` returns under them, or beside them when it sets `showcaseWidth`, and a drawing of what the lesson does on a stage under them when the test sets `stageHeight`, or beside them when it sets `stageWidth`. Run again repeats the lesson.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Test = require('harness.test')
local Unsupported = require('harness.unsupported')

local ModuleTest = haylen.class('ModuleTest', Test)

ModuleTest.hint = 'Run again repeats the lesson.'
ModuleTest.stageRadius = 16

-- The code of a test, as a list of `{title, code}` excerpts that the code card shows in order, each under a comment with its title.
ModuleTest.excerpts = {}

function ModuleTest:init(entry)
    ModuleTest.super.init(self, entry)
    self.results = Results(entry.code)
end

function ModuleTest:enter()
    local run = ui.button{id = 'run', text = 'Run again', variant = 'primary', onClick = function() self:start() end}
    local content = {self.results:view('Checks', {action = run})}
    if self.showcaseWidth then
        content = {ui.row{grow = 1, gap = 16, align = 'stretch', content[1], ui.column{width = self.showcaseWidth, gap = 16, align = 'stretch', children = self:showcase()}}}
    else
        for _, node in ipairs(self:showcase()) do
            content[#content + 1] = node
        end
    end
    if self.stageHeight then
        content[#content + 1] = ui.playArea{id = 'stage', height = self.stageHeight, align = 'stretch', focusable = false}
    elseif self.stageWidth then
        content = {ui.row{grow = 1, gap = 16, align = 'stretch', ui.column{grow = 1, gap = 16, align = 'stretch', children = content}, ui.playArea{id = 'stage', width = self.stageWidth, align = 'stretch', focusable = false}}}
    end
    self:frame{hint = self.hint, focus = 'run', content = content, code = Unsupported.codeOf(self)}
    self.results:show(self.gui)
    self:start()
end

-- The nodes a test shows under its checks, such as a clock.
function ModuleTest:showcase()
    return {}
end

-- Runs the lesson in a task of the scene, which stops for good when the test exits, and one run at a time.
function ModuleTest:start()
    if self.running then
        return
    end
    self.running = true
    self.results:clear()
    self:set('run', {text = 'Running…', enabled = false})
    haylen.spawn(function()
        self:run()
        self.running = false
        self:set('run', {text = 'Run again', enabled = true})
    end, {owner = self})
end

function ModuleTest:run()
end

function ModuleTest:check(key, name, passed, detail)
    self.results:set(key, passed and 'pass' or 'fail', name, detail)
end

function ModuleTest:update(dt)
    ModuleTest.super.update(self, dt)
    self:status(self.results:summary())
end

-- The stage of a test draws on a card of its own, rounded like the panels, instead of the square stage of the harness.
function ModuleTest:render()
    if not self.area then
        return
    end
    graphics2d.beginWorld(self.camera)
    graphics2d.drawShape({0, 0, self.area.width, self.area.height}, {radius = ModuleTest.stageRadius, color = Test.surface, borderWidth = 2, borderColor = Test.line, layer = -100})
    self:draw(self.area)
end

-- Returns a value for a to-be-closed variable that closes `resource` when the variable leaves its scope, which also happens when the test exits while its task waits.
function ModuleTest.closing(resource)
    return setmetatable({}, {__close = function()
        resource:close()
    end})
end

return ModuleTest
