-- The function `http.client.open` resolves once the status and the headers are there, with `contentLength`, which tells how much is coming, and `response:read()` hands the body over chunk by chunk. The finished file goes to the user folder with Varn `fs`. The browser streams through `fetch` the same way, with the headers that the CORS rules of the service expose to the page.
local fs = require('fs')
local haylen = require('haylen')
local http = require('http')
local storage = require('haylen.storage')
local ui = require('haylen.ui')

local Test = require('harness.test')
local readout = require('categories.network.readout')
local services = require('categories.network.services')

local Download = haylen.class('Download', Test)

Download.code = [[
async.spawn(function()
    local response <close> = http.client.open({url = url, timeoutSeconds = 30}):await()
    for chunk in function() return response:read():await() end do chunks[#chunks + 1] = chunk end
    fs.writeFile(storage.root() .. '/downloads/large-file.bin', table.concat(chunks)):await()
end)]]

function Download:init(entry)
    Download.super.init(self, entry)
    self.choice = services.downloads[1]
    self.received = 0
    self.expected = nil
    self.running = false
end

function Download:enter()
    local items = {}
    for index, choice in ipairs(services.downloads) do
        items[index] = {id = choice.id, text = choice.text, caption = choice.caption, image = choice.icon, iconColor = false}
    end
    self:frame{
        code = Download.code,
        hint = 'Pick what to download, then stream it with progress or fetch it in one piece. The file is saved in the downloads folder of the user folder.',
        focus = 'files',
        content = {ui.row{grow = 1, gap = 24,
            ui.panel{width = 640, align = 'stretch', gap = 12,
                ui.list{id = 'files', items = items, selected = self.choice.id, onSelect = function(event)
                    for _, choice in ipairs(services.downloads) do
                        if choice.id == event.item then
                            self.choice = choice
                        end
                    end
                end},
                ui.button{id = 'stream', text = 'Stream with progress', variant = 'primary', align = 'stretch', onClick = function()
                    self:stream()
                end},
                ui.button{id = 'fetch', text = 'Fetch in one piece', align = 'stretch', onClick = function()
                    self:fetch()
                end},
            },
            ui.panel{grow = 1, align = 'stretch', gap = 16,
                ui.label{id = 'url', text = '', font = 'monospace', color = 'accentText'},
                ui.progress{id = 'progress', value = 0, text = 'Nothing downloaded yet'},
                ui.row{gap = 16, ui.busyIndicator{id = 'busy', size = 40, visible = false}, ui.label{id = 'outcome', text = 'Pick a file and stream it.', color = 'textMuted', grow = 1}},
                ui.label{id = 'result', text = '', color = 'textMuted'},
                ui.card{grow = 1, gap = 12, align = 'stretch',
                    ui.sectionTitle{text = 'Downloads of this visit'},
                    ui.label{id = 'historyEmpty', text = 'Every finished download lands here with its size, its speed and where it was saved.', color = 'textMuted'},
                    ui.scroll{grow = 1, height = 0, focusable = false, ui.list{id = 'history', items = {}}},
                },
            },
        }},
    }
    self:stream()
    self:expect{failure = 'The download did not arrive whole in the user folder.', seconds = 32, server = self.choice.url, check = function()
        return self.savedBytes ~= nil and self.savedBytes == self.expected, self.problem
    end}
end

-- The chunks arrive through callbacks of Varn, which only count bytes, and the page reads the count once per frame.
function Download:update(dt)
    Download.super.update(self, dt)
    if not self.running then
        return
    end
    local fraction = self.expected and self.received / self.expected or 0
    local total = self.expected and ' of ' .. readout.bytes(self.expected) or ', size unknown'
    self:set('progress', {value = math.min(1, fraction), text = readout.bytes(self.received) .. total})
end

function Download:begin(how)
    self.running = true
    self.received = 0
    self.expected = nil
    self.started = readout.millis()
    self:set('url', {text = how .. ' ' .. self.choice.url})
    self:set('busy', {visible = true})
    self:set('outcome', {text = 'Connecting', color = 'text'})
    self:set('result', {text = ''})
end

-- Stops the progress and shows the outcome, saving the data when there is some.
function Download:finish(data, failure)
    self.running = false
    self:set('busy', {visible = false})
    if data == nil then
        self.problem = tostring(failure)
        self:set('outcome', {text = 'The download failed: ' .. tostring(failure), color = 'dangerText'})
        return
    end
    local seconds = math.max(0.001, (readout.millis() - self.started) / 1000)
    self:set('progress', {value = 1, text = readout.bytes(#data)})
    local speed = string.format('%s in %.1f s, %s per second', readout.bytes(#data), seconds, readout.bytes(#data / seconds))
    self:set('outcome', {text = 'Received ' .. speed .. '.', color = 'successText'})
    local folder = storage.root() .. '/downloads'
    fs.mkdir(folder):await()
    local saved, problem = fs.writeFile(folder .. '/' .. self.choice.file, data):await()
    self.savedBytes, self.problem = saved and #data or nil, problem and tostring(problem)
    self:set('result', {text = saved and 'Saved as "' .. folder .. '/' .. self.choice.file .. '".' or 'Saving failed: ' .. tostring(problem)})
    self.finished = (self.finished or 0) + 1
    self.history = self.history or {}
    table.insert(self.history, 1, {id = 'download-' .. self.finished, text = self.choice.text, caption = speed .. (saved and ', saved as "' .. self.choice.file .. '"' or ', not saved'), image = self.choice.icon, iconColor = false})
    self:set('history', {items = self.history})
    self:set('historyEmpty', {visible = false})
end

function Download:stream()
    if self.running then
        return
    end
    self:begin('Streaming')
    local chunks = {}
    haylen.spawn(function()
        local response <close>, failure = http.client.open({url = self.choice.url, timeoutSeconds = 30}):await()
        if response == nil then
            self:finish(nil, failure)
            return
        end
        if not response.ok then
            local refusal = services.refusal(response.status)
            if refusal then
                self:notRun(refusal)
            end
            self:finish(nil, 'the server answered ' .. response.status)
            return
        end

        self.expected = response.contentLength
        local chunk
        repeat
            chunk, failure = response:read():await()
            if chunk then
                chunks[#chunks + 1] = chunk
                self.received = self.received + #chunk
            end
        until chunk == nil
        if failure then
            self:finish(nil, failure)
        else
            self:finish(table.concat(chunks))
        end
    end, {owner = self})
end

function Download:fetch()
    if self.running then
        return
    end
    self:begin('Fetching')
    haylen.spawn(function()
        local response, failure = http.client.get(self.choice.url, {timeoutSeconds = 30}):await()
        if response == nil then
            self:finish(nil, failure)
        elseif not response.ok then
            self:finish(nil, 'the server answered ' .. response.status)
        else
            self.received = #response.body
            self:finish(response.body)
        end
    end, {owner = self})
end

return Download
