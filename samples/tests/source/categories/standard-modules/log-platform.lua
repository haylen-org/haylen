-- Varn's "log" and "platform" modules: leveled lines with structured fields that reach the log of the engine, and what Varn reports about the device and itself.
local debug = require('haylen.debug')
local engineLog = require('haylen.log')
local haylen = require('haylen')
local log = require('log')
local platform = require('platform')
local timer = require('haylen.timer')
local ui = require('haylen.ui')

local ModuleTest = require('categories.standard-modules.module-test')

local LogPlatform = haylen.class('LogPlatform', ModuleTest)

-- The test writes lines of every level to the log.
LogPlatform.writesLog = true

LogPlatform.tones = {debug = 'neutral', info = 'information', warning = 'warning', error = 'danger'}

LogPlatform.hint = 'The lesson reads its own lines back from "debug.recentLog", which keeps the recent lines of the app, the engine and Varn, and a sink of the app hears each warning as it is written. Run again repeats the lesson.'

LogPlatform.excerpts = {
    {'Log', [[
log.info('Chest opened', {gold = 12})
log.warn('Low tide', {depth = 2})
log.debug('Below the level, so dropped.')
log.setLevel('warn')
log.info('Dropped while the level is "warn".')
log.setLevel('info')
engineLog.addSink(function(lines) show(lines[1].message) end, {owner = self, level = 'warning'})
for _, line in ipairs(debug.recentLog(10)) do
    print(line.level, line.message)
end]]},
    {'Platform', [[
print(platform.os(), platform.arch())
print(platform.cpuCount(), platform.pointerSize())
print(platform.endianness(), platform.hostVersion())
print(platform.libraryFilename('native-test'))]]},
}

-- The lines of the lesson as the engine log keeps them, which the run fills in.
function LogPlatform:showcase()
    return {ui.card{align = 'stretch', gap = 10,
        ui.label{text = 'The lines of the lesson in the engine log', font = 'heading'},
        ui.column{id = 'logLines', gap = 8, align = 'stretch'},
    }}
end

-- The text of a line of the log without the time and the level that the log puts in front of it.
function LogPlatform.plain(text)
    local tags = 1
    while tags > 0 do
        text, tags = text:gsub('^%b[]%s*', '', 1)
    end
    return text
end

-- Shows each line with its level once, as a badge, and its text without the tags the log puts in front of it.
function LogPlatform:showLines()
    local rows = {}
    for index, line in ipairs(self.lines) do
        rows[index] = ui.row{gap = 12, ui.badge{text = line.level:sub(1, 1):upper() .. line.level:sub(2), tone = LogPlatform.tones[line.level] or 'neutral', width = 130}, ui.label{text = LogPlatform.plain(line.message), font = 'monospace', grow = 1}}
    end
    self.gui:replaceChildren('logLines', rows)
end

function LogPlatform:run()
    self.heard = {}
    local sink = engineLog.addSink(function(lines)
        for _, line in ipairs(lines) do
            self.heard[#self.heard + 1] = line
        end
    end, {owner = self, level = 'warning'})
    self:logLines()
    self:system()
    self:hearSink(sink)
end

-- Writes at fixed levels and restores the level of the app at the end, which "haylen.log.setLevel" sets for the engine and Varn alike.
function LogPlatform:logLines()
    local previous = engineLog.level()
    log.setLevel('info')
    log.info('Chest opened', {gold = 12})
    log.warn('Low tide', {depth = 2})
    log.debug('Below the level, so dropped.')
    log.setLevel('warn')
    log.info('Dropped while the level is "warn".')
    log.setLevel('info')
    log.info('Written again at the level "info".')
    engineLog.setLevel(previous)

    local opened, tide = self:find('Chest opened'), self:find('Low tide')
    self.lines = {opened, tide, self:find('Written again at the level')}
    self:showLines()
    self:check('fields', 'Structured fields', opened ~= nil and opened.message:find('Chest opened gold=12', 1, true) ~= nil, string.format('The engine log got "%s".', opened and LogPlatform.plain(opened.message) or 'nothing'))
    self:check('levels', 'Levels', tide ~= nil and tide.level == 'warning' and tide.message:find('depth=2', 1, true) ~= nil, string.format('The line of "log.warn" arrived at the level "%s" of the engine.', tide and tide.level or 'none'))
    self:check('debug', 'Below the level', self:find('Below the level, so dropped.') == nil, 'The function "log.debug" wrote nothing, since the level was "info".')
    self:check('raised', 'Raising the level', self:find('Dropped while the level is') == nil and self:find('Written again at the level') ~= nil, 'The function "log.info" wrote nothing while the level was "warn", and wrote again once it was back at "info".')
end

-- The sink hears the lines of a frame together in the next one, and only those from its level up.
function LogPlatform:hearSink(sink)
    timer.waitAsync(0.1):await()
    sink:disconnect()
    local tide, chest = false, false
    for _, line in ipairs(self.heard) do
        tide = tide or line.level == 'warning' and line.message:find('Low tide', 1, true) ~= nil
        chest = chest or line.message:find('Chest opened', 1, true) ~= nil
    end
    self:check('sink', 'A sink of the app', tide and not chest, 'The sink of "haylen.log.addSink" heard the warning of the low tide a frame later and not the chest, which lies below its level.')
end

-- Returns the newest line of the recent log that contains `text`.
function LogPlatform:find(text)
    local lines = debug.recentLog(20)
    for index = #lines, 1, -1 do
        if lines[index].message:find(text, 1, true) then
            return lines[index]
        end
    end
    return nil
end

function LogPlatform:system()
    local cpus, pointer, order = platform.cpuCount(), platform.pointerSize(), platform.endianness()
    self:check('system', 'The device', cpus >= 1 and (pointer == 4 or pointer == 8), string.format('Varn runs on "%s" with the architecture "%s", %d %s, %d-byte pointers and %s-endian numbers.', platform.os(), platform.arch(), cpus, cpus == 1 and 'processor' or 'processors', pointer, order))

    local version = platform.version
    self:check('version', 'The version of Varn', platform.hostVersion() == version.string, string.format('Varn %s, which "platform.version" splits into %d, %d and %d.', platform.hostVersion(), version.major, version.minor, version.patch))

    self.results:set('library', 'info', 'Library names', string.format('A library named "native-test" is the file "%s" here, from the prefix "%s" and the suffix "%s".', platform.libraryFilename('native-test'), platform.libPrefix(), platform.shlibSuffix()))
    self.results:set('names', 'info', 'Two names for the platform', string.format('Varn says "%s" and "haylen.platform" says "%s", because the engine gives its own names to platforms such as the headless platform and the browser.', platform.os(), haylen.platform))
end

return LogPlatform
