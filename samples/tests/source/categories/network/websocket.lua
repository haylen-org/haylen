-- The function `net.connectWebSocket` connects in the background and reports `connected`, `message`, `error` and `closed`, `send` and `sendBinary` send text and raw bytes, and `close` ends the connection with a code. The socket answers the pings of the server by itself, so the ping here is a message the echo server sends back, which measures the round trip.
local haylen = require('haylen')
local net = require('haylen.net')
local ui = require('haylen.ui')

local Test = require('harness.test')
local readout = require('categories.network.readout')
local services = require('categories.network.services')

local WebSocket = haylen.class('WebSocket', Test)

WebSocket.code = [[
local socket = net.connectWebSocket('wss://echo.websocket.org')
socket:on('connected', function() socket:send('Hello from Haylen!') end)
socket:on('message', function(data, binary) print(binary and #data .. ' bytes' or data) end)
socket:sendBinary(string.char(0x48, 0x4C, 0x00, 0xFF))
socket:close(4000, 'the app is done')]]

WebSocket.tones = {connecting = 'information', open = 'success', reconnecting = 'warning', closing = 'warning', closed = 'danger'}
WebSocket.states = {connecting = 'Connecting', open = 'Connected', reconnecting = 'Reconnecting', closing = 'Closing', closed = 'Closed'}
WebSocket.ping = 'ping '
-- The controls that need an open socket.
WebSocket.sending = {'close', 'closeApp', 'send', 'binary', 'ping'}

-- A count with its name, which the panel keeps up to date.
function WebSocket.metric(id, title, value)
    return ui.card{grow = 1, gap = 2, padding = {12, 18},
        ui.label{text = title, font = 'caption', color = 'textMuted'},
        ui.label{id = id, text = value, font = 'heading', wrap = false},
    }
end

function WebSocket:init(entry)
    WebSocket.super.init(self, entry)
    self.text = 'Hello from Haylen!'
    self.sent = 0
    self.messages = {sent = 0, received = 0}
    self.lines = {}
    self.logged = 0
end

function WebSocket:enter()
    self:frame{
        code = WebSocket.code,
        hint = 'Connect, then send text, binary data or a ping. The echo server sends everything back. Close ends the connection with the code 1000, or 4000 for a code of the app.',
        focus = 'connect',
        content = {ui.row{grow = 1, gap = 24,
            ui.panel{width = 640, align = 'stretch', gap = 12,
                ui.statusIndicator{id = 'state', text = 'Not connected', tone = 'neutral'},
                ui.label{text = services.echo, font = 'monospace', color = 'textMuted'},
                ui.row{wrap = true, gap = 12,
                    ui.button{id = 'connect', text = 'Connect', variant = 'primary', grow = 1, onClick = function()
                        self:connect()
                    end},
                    ui.button{id = 'close', text = 'Close', grow = 1, onClick = function()
                        self:close(1000, 'bye')
                    end},
                    ui.button{id = 'closeApp', text = 'Close 4000', grow = 1, onClick = function()
                        self:close(4000, 'the app is done')
                    end},
                },
                ui.sectionTitle{text = 'Send', margin = {12, 0, 0, 0}},
                ui.textField{id = 'message', accessibilityLabel = 'Message', value = self.text, maxLength = 200, returnKey = 'send', onChange = function(event)
                    self.text = event.value
                end, onSubmit = function()
                    self:sendText(self.text)
                end},
                ui.grid{columns = 3, gap = 12,
                    ui.button{id = 'send', text = 'Send text', align = 'stretch', onClick = function()
                        self:sendText(self.text)
                    end},
                    ui.button{id = 'binary', text = 'Send binary', align = 'stretch', onClick = function()
                        self:sendBinary()
                    end},
                    ui.button{id = 'ping', text = 'Ping', align = 'stretch', onClick = function()
                        self:sendText(WebSocket.ping .. readout.millis())
                    end},
                },
                ui.row{gap = 12, align = 'stretch', alignItems = 'stretch', margin = {12, 0, 0, 0},
                    WebSocket.metric('sentCount', 'Sent', '0'),
                    WebSocket.metric('receivedCount', 'Received', '0'),
                    WebSocket.metric('roundTrip', 'Round trip', 'No ping'),
                },
            },
            ui.panel{grow = 1, align = 'stretch', gap = 12,
                ui.sectionTitle{text = 'What happened'},
                ui.scroll{grow = 1, height = 0, focusable = false, ui.list{id = 'events', items = {}}},
            },
        }},
    }
    self:connect()
    self:expect{failure = 'The ping did not come back from the echo server over the secure WebSocket.', seconds = 15, server = services.echo, check = function()
        return self.returned == true, self.problem
    end}
end

function WebSocket:update(dt)
    WebSocket.super.update(self, dt)
    local state = self.socket and self.socket.state or 'not connected'
    if state ~= self.state then
        self.state = state
        self:set('state', {text = WebSocket.states[state] or 'Not connected', tone = WebSocket.tones[state] or 'neutral'})
        self:set('connect', {variant = (state == 'closed' or state == 'not connected') and 'primary' or 'default'})
        for _, id in ipairs(WebSocket.sending) do
            self:set(id, {enabled = state == 'open'})
        end
    end
end

function WebSocket:record(text, detail)
    self.logged = self.logged + 1
    table.insert(self.lines, 1, {id = 'line-' .. self.logged, text = text, caption = readout.clock() .. (detail and '  ' .. detail or '')})
    self.lines[80] = nil
    self:set('events', {items = self.lines})
    self:log('%s%s', text, detail and '. ' .. detail or '')
end

-- Opens a new socket unless one is open or on its way, and listens to all of its events until the test ends.
function WebSocket:connect()
    if self.socket and self.socket.state ~= 'closed' then
        self:record('The socket is "' .. self.socket.state .. '" already')
        return
    end
    local socket = net.connectWebSocket(services.echo, {owner = self})
    self.socket = socket
    self:record('Called "net.connectWebSocket(url)"', 'Connecting to "' .. socket.url .. '"')
    socket:on('connected', function()
        self:record('Event "connected"', 'The connection is up')
        self:sendText(self.text)
        self:sendText(WebSocket.ping .. readout.millis())
    end, {owner = self})
    socket:on('message', function(data, binary)
        self:receive(data, binary)
    end, {owner = self})
    socket:on('error', function(failure)
        self.problem = failure.message
        self:record('Event "error"', failure.code .. ': ' .. failure.message)
    end, {owner = self})
    socket:on('closed', function(code, reason)
        self:record('Event "closed"', string.format('Code %d%s', code, reason ~= '' and ', ' .. reason or ''))
    end, {owner = self})
end

function WebSocket:close(code, reason)
    if self.socket then
        self.socket:close(code, reason)
        self:record(string.format('Called "socket:close(%d)"', code), 'The state is "' .. self.socket.state .. '"')
    end
end

-- Sending needs an open socket, so a press before it opens tells the player instead of raising.
function WebSocket:ready()
    if self.socket and self.socket.state == 'open' then
        return true
    end
    self:record('Not sent', 'The socket is not open')
    return false
end

function WebSocket:sendText(text)
    if self:ready() then
        self.socket:send(text)
        self:count('sent')
        local sentAt = WebSocket.pingTime(text)
        self:record('Called "socket:send"', sentAt and string.format('A ping with the time it left, %s', WebSocket.clock(sentAt)) or text)
    end
end

-- The time in milliseconds that a ping carries, or nothing for another text.
function WebSocket.pingTime(text)
    local sentAt = text:match('^' .. WebSocket.ping .. '(%d+)$')
    return sentAt and tonumber(sentAt)
end

-- A time in milliseconds of the wall clock as the clock of the device with its milliseconds.
function WebSocket.clock(milliseconds)
    return string.format('%s.%03d', os.date('%H:%M:%S', milliseconds // 1000), milliseconds % 1000)
end

-- Packs a counter and the time into eight little-endian bytes.
function WebSocket:sendBinary()
    if self:ready() then
        self.sent = self.sent + 1
        local bytes = string.pack('<I4f', self.sent, haylen.elapsed())
        self.socket:sendBinary(bytes)
        self:count('sent')
        self:record('Called "socket:sendBinary"', #bytes .. ' bytes: ' .. readout.hex(bytes))
    end
end

function WebSocket:count(direction)
    self.messages[direction] = self.messages[direction] + 1
    self:set(direction .. 'Count', {text = tostring(self.messages[direction])})
end

function WebSocket:receive(data, binary)
    self:count('received')
    if binary and #data == 8 then
        local count, time = string.unpack('<I4f', data)
        self:record('Event "message", binary', string.format('%d bytes: %s, counter %d, time %.2f', #data, readout.hex(data), count, time))
        return
    end
    if binary then
        self:record('Event "message", binary', #data .. ' bytes: ' .. readout.hex(data))
        return
    end
    local sentAt = WebSocket.pingTime(data)
    if sentAt then
        local roundTrip = readout.millis() - sentAt
        self.returned = true
        self:set('roundTrip', {text = string.format('%d ms', roundTrip)})
        self:record('Event "message", text', string.format('The ping that left at %s, back after %d ms', WebSocket.clock(sentAt), roundTrip))
        return
    end
    self:record('Event "message", text', data)
end

return WebSocket
