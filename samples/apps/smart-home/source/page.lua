local haylen = require('haylen')
local ui = require('haylen.ui')

local Home = require('home')
local Style = require('style')
local Text = require('text')

local Page = haylen.class('HomePage', ui.Screen)

local modes = {{id = 'heat', text = 'Heat'}, {id = 'cool', text = 'Cool'}, {id = 'auto', text = 'Auto'}, {id = 'off', text = 'Off'}}
local modeText = {heat = 'Heating', cool = 'Cooling', auto = 'Automatic', off = 'Off'}
local alarms = {{id = 'off', text = 'Disarmed'}, {id = 'home', text = 'Home'}, {id = 'away', text = 'Away'}}
local alarmText = {off = 'Disarmed', home = 'Armed home', away = 'Armed away'}
local colorNames = {}
for _, color in ipairs(Home.lightColors) do
    colorNames[color.id] = color.text
end
local deviceStyles = {
    lights = {background = '#FF573E30', border = '#FF8D6549', color = Style.color.accent},
    climate = {background = '#FF2C4767', border = '#FF4B789F', color = Style.color.sky},
    blinds = {background = '#FF2C4C4E', border = '#FF4B7776', color = Style.color.teal},
    speaker = {background = '#FF493B64', border = '#FF786499', color = Style.color.violet},
}

local function icon(name, size, color)
    return ui.icon{image = '@home-' .. name, size = size or 27, color = color or 'accentText'}
end

local function title(name, text, trailing)
    return ui.row{gap = 12, icon(name), ui.label{text = text, font = 'heading', grow = 1}, trailing}
end

local function card(children)
    children.style = Style.card
    children.gap = children.gap or 18
    children.padding = children.padding or 24
    children.align = 'stretch'
    return ui.panel(children)
end

local function stat(id, query, symbol)
    return card{
        gap = 9,
        ui.row{gap = 10, icon(symbol, 25), ui.label{text = query, font = 'caption', color = 'textMuted', grow = 1}},
        ui.label{id = id, text = '', font = 'heading', wrap = false, minScale = 0.8},
    }
end

local function control(options)
    if options.icon then
        options.icon = '@home-' .. options.icon
        options.iconColor = options.iconColor or 'text'
    end
    return ui.button(options)
end

function Page:init(id, home)
    self.id, self.home, self.values = id, home, {}
end

function Page:build()
    return ui.scroll{
        align = 'stretch', fill = true,
        ui.column{gap = 23, padding = {2, 0, 20, 0}, alignItems = 'stretch', self[self.id](self)},
    }
end

function Page:hero()
    return ui.stack{
        height = 478,
        ui.image{image = '@home-artwork', fit = 'cover', radius = 27, anchor = 'stretch', anchorTo = 'parent', accessibilityLabel = 'Atrium House at dusk'},
        ui.image{image = '@home-shade', fit = 'fill', radius = 27, anchor = 'stretch', anchorTo = 'parent', accessibilityHidden = true},
        ui.column{
            anchor = 'stretchBottom', anchorTo = 'parent', margin = {0, 27, 25, 27}, gap = 6,
            ui.label{text = 'Atrium House', font = 'title', style = {fonts = {title = {size = 55, bold = true}}}, wrap = false, minScale = 0.72},
            ui.label{id = 'hero-summary', text = '', font = 'body', color = 'textMuted'},
        },
    }
end

function Page:sceneButtons()
    local buttons = {}
    for index, id in ipairs(Home.sceneOrder) do
        local scene = Home.scenes[id]
        buttons[index] = control{id = 'scene-' .. id, text = scene.text, icon = scene.icon, iconPlacement = 'top', height = 106, accessibilityLabel = scene.text .. ' scene', onClick = function() self.home:applyScene(id) end}
    end
    return card{
        gap = 17,
        title('moon', 'Scenes'),
        ui.grid{columns = 2, gap = 12, alignItems = 'stretch', children = buttons},
    }
end

function Page:thermostat(large)
    local home = self.home
    local dial = ui.stack{
        width = large and 425 or 321, height = large and 425 or 321,
        ui.image{image = '@home-dial', anchor = 'stretch', anchorTo = 'parent', fit = 'contain', accessibilityHidden = true},
        ui.column{
            gap = 1, anchor = 'center', anchorTo = 'parent', alignItems = 'center',
            ui.row{justify = 'center', gap = 4,
                ui.label{id = 'target', text = '', font = 'title', style = {fonts = {title = {size = large and 69 or 56, bold = true}}}},
                ui.label{text = '°C', font = 'body', color = 'textMuted'},
            },
            ui.label{text = 'Target', font = 'caption', color = 'textMuted'},
        },
        ui.label{text = '10°', font = 'caption', color = 'textMuted', anchor = 'bottomLeft', anchorTo = 'parent', margin = {0, 0, 13, 9}},
        ui.label{text = '30°', font = 'caption', color = 'textMuted', anchor = 'bottomRight', anchorTo = 'parent', margin = {0, 9, 13, 0}},
    }
    return card{
        minWidth = 320, grow = 1, gap = 13,
        title('thermostat', 'Climate', ui.label{id = 'climate-mode', text = '', color = 'accentText', font = 'caption'}),
        ui.row{justify = 'center', dial},
        ui.row{
            gap = 10,
            control{id = 'cooler', icon = 'minus', width = 54, accessibilityLabel = 'Lower target temperature', onClick = function() home:adjustTemperature(-0.5) end},
            ui.label{id = 'indoor', text = '', font = 'body', textAlign = 'center', grow = 1, wrap = false, minScale = 0.8},
            control{id = 'warmer', icon = 'plus', width = 54, accessibilityLabel = 'Raise target temperature', onClick = function() home:adjustTemperature(0.5) end},
        },
        ui.segmentedControl{
            id = 'mode', items = modes, selected = home.climate.mode, align = 'stretch', accessibilityLabel = 'Climate mode',
            onChange = function(event)
                home.climate.mode = event.value
                home:customize()
            end,
        },
    }
end

local function summaryRow(id, label, symbol)
    return ui.row{height = 57, gap = 12,
        icon(symbol, 23),
        ui.label{text = label, grow = 1, font = 'body'},
        ui.label{id = id, text = '', font = 'caption', textAlign = 'end'},
    }
end

local function gridReading(grid)
    if math.abs(grid) < 0.05 then
        return 'Balanced'
    end
    return Text.format(grid < 0 and '%.1f kW out' or '%.1f kW in', math.abs(grid), 0.1)
end

function Page:overviewEnergy()
    return card{
        gap = 14,
        title('energy', 'Energy today'),
        ui.row{
            gap = 14,
            ui.label{id = 'overview-energy', text = '', font = 'title'},
            ui.label{text = 'Household use', font = 'caption', color = 'textMuted'},
        },
        ui.panel{style = Style.inset, padding = {10, 12}, gap = 8,
            ui.image{image = '@home-power-chart', height = 237, fit = 'fill', align = 'stretch', accessibilityLabel = 'Today’s solar profile and household use'},
            ui.row{justify = 'spaceBetween',
                ui.label{text = '00:00', font = 'caption', color = 'textMuted'},
                ui.label{text = '12:00', font = 'caption', color = 'textMuted'},
                ui.label{text = '24:00', font = 'caption', color = 'textMuted'},
            },
        },
        ui.row{padding = {3, 0, 0, 0}, gap = 14,
            icon('sun', 22), ui.label{text = 'Solar output', font = 'caption', color = 'textMuted', grow = 1},
            ui.label{id = 'overview-solar', text = '', font = 'body'},
        },
        ui.divider{},
        ui.row{gap = 14,
            icon('energy', 22, 'success'), ui.label{text = 'Grid exchange', font = 'caption', color = 'textMuted', grow = 1},
            ui.label{id = 'overview-grid', text = '', font = 'body'},
        },
    }
end

function Page:overviewEnvironment()
    return card{
        gap = 14,
        title('sun', 'Environment'),
        ui.row{gap = 14, height = 115,
            icon('sun', 63),
            ui.column{gap = 1,
                ui.label{id = 'overview-outdoor', text = '', font = 'title', style = {fonts = {title = {size = 50, bold = true}}}},
                ui.label{text = 'Outdoor temperature', font = 'caption', color = 'textMuted'},
            },
        },
        ui.divider{},
        summaryRow('overview-indoor', 'Indoor', 'thermostat'),
        summaryRow('overview-humidity', 'Humidity', 'drop'),
    }
end

local function quickDevice(id, label, symbol, action)
    return control{
        id = 'quick-' .. id, text = label, icon = symbol, iconPlacement = 'top', height = 165,
        accessibilityLabel = 'Toggle ' .. label:lower(), onClick = action,
    }
end

function Page:overviewDevices()
    local home = self.home
    return card{
        title('devices', 'Quick controls'),
        ui.grid{columns = 2, gap = 12, alignItems = 'stretch',
            quickDevice('lights', 'Living room lights', 'bulb', function()
                local room = home:room('living')
                home:setRoomPower(room, not room.on)
            end),
            quickDevice('climate', 'Climate', 'thermostat', function()
                home.climate.mode = home.climate.mode == 'off' and 'auto' or 'off'
                home:customize()
            end),
            quickDevice('blinds', 'Blinds', 'blinds', function()
                home.blinds = home.blinds == 0 and 100 or 0
                home:customize()
            end),
            quickDevice('speaker', 'Speaker', 'speaker', function()
                home.speaker.playing = not home.speaker.playing
                home:customize()
            end),
        },
    }
end

function Page:overview()
    return ui.row{
        gap = 18, lineGap = 18, wrap = true, alignItems = 'stretch',
        ui.column{grow = 1.58, minWidth = 412, gap = 18, self:hero(), self:overviewEnergy()},
        ui.column{grow = 1, minWidth = 328, gap = 18,
            self:overviewEnvironment(),
            card{
                gap = 8,
                title('shield', 'Home status'),
                summaryRow('overview-lights', 'Lighting', 'bulb'),
                ui.divider{},
                summaryRow('overview-security', 'Alarm', 'shield'),
                ui.divider{},
                summaryRow('overview-battery', 'Battery', 'battery'),
            },
            self:sceneButtons(),
        },
        ui.column{grow = 1.18, minWidth = 420, gap = 18, self:thermostat(), self:overviewDevices()},
    }
end

function Page:roomCard(room)
    local prefix = room.id .. '-'
    local swatches = {}
    for index, entry in ipairs(Home.lightColors) do
        swatches[index] = ui.column{gap = 9, alignItems = 'center', grow = 1, minWidth = 54,
            ui.button{id = prefix .. entry.id, width = 57, height = 57, accessibilityLabel = room.text .. ' ' .. entry.text:lower() .. ' light',
                onClick = function() self.home:setRoomColor(room, entry.id) end},
            ui.label{text = entry.text, font = 'caption', color = 'textMuted', accessibilityHidden = true},
        }
    end
    return card{
        gap = 19,
        title(room.icon, room.text, ui.toggle{id = prefix .. 'on', accessibilityLabel = room.text .. ' lights', checked = room.on, onChange = function(event) self.home:setRoomPower(room, event.checked) end}),
        ui.panel{style = Style.inset, padding = {16, 17}, gap = 4,
            ui.row{gap = 10, icon('bulb', 23), ui.label{id = prefix .. 'state', text = '', color = 'textMuted'}},
            ui.slider{id = prefix .. 'level', min = 0, max = 100, step = 1, value = room.level, align = 'stretch', accessibilityLabel = room.text .. ' brightness', onChange = function(event) self.home:setRoomLevel(room, event.value) end},
        },
        ui.row{gap = 7, minHeight = 103, children = swatches},
    }
end

function Page:rooms()
    local cards = {}
    for index, room in ipairs(self.home.rooms) do
        cards[index] = self:roomCard(room)
    end
    return ui.grid{columns = 2, minColumnWidth = 380, gap = 18, alignItems = 'stretch', children = cards}
end

function Page:climate()
    return ui.row{
        gap = 20, lineGap = 20, wrap = true, alignItems = 'stretch',
        self:thermostat(true),
        ui.column{grow = 1, minWidth = 300, gap = 18,
            self:overviewEnvironment(),
            card{
                title('thermostat', 'Temperature difference'),
                ui.label{id = 'temperature-gap', text = '', font = 'title'},
                ui.label{text = 'Indoor temperature compared with target', font = 'caption', color = 'textMuted'},
            },
        },
    }
end

function Page:security()
    local home = self.home
    local locks = {}
    for index, lock in ipairs(home.locks) do
        local prefix = 'lock-' .. lock.id
        locks[index] = ui.row{gap = 13, height = 61,
            ui.icon{id = prefix .. '-icon', size = 25, color = 'textMuted', image = '@home-lock'},
            ui.column{gap = 1, grow = 1, ui.label{text = lock.text}, ui.label{id = prefix .. '-state', text = '', font = 'caption', color = 'textMuted'}},
            ui.toggle{id = prefix, checked = lock.locked, accessibilityLabel = lock.text .. ' locked', onChange = function(event)
                lock.locked = event.checked
                home:customize()
            end},
        }
    end
    return ui.row{gap = 20, lineGap = 20, wrap = true, alignItems = 'stretch',
        card{
            grow = 1, minWidth = 320,
            title('shield', 'Locks and alarm'),
            ui.label{id = 'locked-count', text = '', font = 'title'},
            ui.label{text = 'Alarm mode', font = 'caption', color = 'textMuted'},
            ui.segmentedControl{id = 'alarm', items = alarms, selected = home.alarm, align = 'stretch', accessibilityLabel = 'Alarm mode', onChange = function(event)
                home.alarm = event.value
                home:customize()
            end},
            ui.divider{},
            ui.column{gap = 4, children = locks},
        },
        card{
            grow = 1, minWidth = 320,
            title('bell', 'Entry activity'),
            ui.column{id = 'activity', gap = 10},
        },
    }
end

function Page:energy()
    local hours = {}
    for _, hour in ipairs({'00:00', '06:00', '12:00', '18:00', '24:00'}) do
        hours[#hours + 1] = ui.label{text = hour, font = 'caption', color = 'textMuted'}
    end
    return ui.column{gap = 18,
        ui.grid{columns = 4, minColumnWidth = 192, gap = 12, alignItems = 'stretch',
            stat('solar', 'Solar output', 'sun'), stat('usage', 'Household use', 'energy'),
            stat('battery', 'Battery charge', 'battery'), stat('grid', 'Grid exchange', 'devices'),
        },
        card{
            title('energy', 'Today’s power'),
            ui.row{gap = 18, wrap = true,
                ui.row{gap = 7, icon('sun', 21), ui.label{text = 'Solar profile', font = 'caption'}},
                ui.row{gap = 7, icon('energy', 21, 'success'), ui.label{text = 'Household use', font = 'caption'}},
                ui.row{gap = 7, icon('clock', 21, 'textMuted'), ui.label{text = 'Current time', font = 'caption'}},
            },
            ui.image{image = '@home-power-chart', aspectRatio = 3.7, align = 'stretch', accessibilityLabel = 'Solar and household power across the simulated day'},
            ui.row{justify = 'spaceBetween', children = hours},
        },
    }
end

function Page:devices()
    local home = self.home
    return ui.grid{columns = 3, minColumnWidth = 325, gap = 18, alignItems = 'stretch',
        card{
            title('speaker', 'Speaker'),
            ui.panel{height = 186, style = Style.inset, align = 'stretch', ui.row{grow = 1, justify = 'center', icon('speaker', 87, 'accentText')}},
            ui.label{text = 'Courtyard', font = 'heading'},
            ui.label{id = 'speaker-state', text = '', color = 'textMuted'},
            control{id = 'playback', text = 'Play', icon = 'play', iconColor = 'onAccent', variant = 'primary', align = 'stretch', onClick = function()
                home.speaker.playing = not home.speaker.playing
                home:customize()
            end},
            ui.label{id = 'volume-label', text = '', font = 'caption', color = 'textMuted'},
            ui.slider{id = 'volume', min = 0, max = 100, step = 1, value = home.speaker.volume, align = 'stretch', accessibilityLabel = 'Speaker volume', onChange = function(event)
                home.speaker.volume = event.value
            end},
        },
        card{
            title('blinds', 'Blinds'),
            ui.panel{height = 186, style = Style.inset, align = 'stretch', ui.row{grow = 1, justify = 'center', icon('blinds', 87, 'success')}},
            ui.label{id = 'blinds-state', text = '', font = 'title'},
            ui.slider{id = 'blinds', min = 0, max = 100, step = 5, value = home.blinds, align = 'stretch', accessibilityLabel = 'Blinds position', onChange = function(event)
                home.blinds = event.value
                home:customize()
            end},
            ui.row{gap = 10,
                control{text = 'Close', grow = 1, accessibilityLabel = 'Close blinds', onClick = function()
                    home.blinds = 0
                    home:customize()
                end},
                control{text = 'Open', grow = 1, accessibilityLabel = 'Open blinds', onClick = function()
                    home.blinds = 100
                    home:customize()
                end},
            },
        },
        card{
            title('washer', 'Laundry'),
            ui.panel{height = 186, style = Style.inset, align = 'stretch', ui.row{grow = 1, justify = 'center', icon('washer', 87, 'success')}},
            ui.label{id = 'washer-state', text = '', font = 'heading'},
            ui.label{id = 'washer-time', text = '', color = 'textMuted'},
            ui.progress{id = 'washer-progress', value = 0, accessibilityLabel = 'Wash cycle progress'},
            control{id = 'washer-control', text = 'Pause cycle', align = 'stretch', onClick = function() home:toggleWasher() end},
        },
    }
end

function Page:show(id, text)
    if self.values[id] ~= text then
        self.values[id] = text
        self.gui:set(id, {text = text})
    end
end

function Page:updateClimate()
    local home = self.home
    self:show('target', Text.format('%.1f', home.climate.target, 0.1))
    self:show('indoor', Text.format('Indoor %.1f °C', home.climate.current, 0.1))
    self:show('climate-mode', modeText[home.climate.mode])
    if self.mode ~= home.climate.mode then
        self.mode = home.climate.mode
        self.gui:set('mode', {selected = self.mode})
    end
end

function Page:updateEnvironment()
    local home = self.home
    self:show('overview-outdoor', Text.format('%.1f °C', home:outdoorTemperature(), 0.1))
    self:show('overview-indoor', Text.format('%.1f °C', home.climate.current, 0.1))
    self:show('overview-humidity', Text.format('%.0f%%', home.climate.humidity, 1))
end

function Page:updateQuickDevices()
    local home = self.home
    local states = {lights = home:room('living').on, climate = home.climate.mode ~= 'off', blinds = home.blinds > 0, speaker = home.speaker.playing}
    for id, active in pairs(states) do
        local style = deviceStyles[id]
        self.gui:set('quick-' .. id, {
            checked = active, iconColor = active and 'accentText' or 'textMuted',
            style = {
                colors = {selection = style.background, raised = active and style.background or Style.color.raised, border = active and style.border or Style.color.line, accentText = style.color},
                metrics = {controlRadius = 20, controlPaddingX = 7, iconSize = 36, contentSpacing = 9},
                fonts = {button = {size = 20}},
            },
        })
    end
end

function Page:updateOverview()
    local home = self.home
    local locked = #home.locks - home:unlockedDoors()
    local scene = home.scene and Home.scenes[home.scene].text or 'Custom'
    local _, grid = home:balance()
    self:show('hero-summary', Text.number(locked) .. ' of ' .. Text.number(#home.locks) .. ' doors locked · ' .. scene)
    self:show('overview-lights', Text.format('%d lights on', home:lightsOn(), 1))
    self:show('overview-security', alarmText[home.alarm])
    self:show('overview-energy', Text.format('%.1f kW', home:consumption(), 0.1))
    self:show('overview-solar', Text.format('%.1f kW', home:solar(), 0.1))
    self:show('overview-grid', gridReading(grid))
    self:show('overview-battery', Text.format('%d%% charged', home.battery * 100, 1))
    self:updateEnvironment()
    if self.revision ~= home.revision then
        self.revision = home.revision
        for _, id in ipairs(Home.sceneOrder) do
            local active = id == home.scene
            self.gui:set('scene-' .. id, {variant = active and 'primary' or 'default', iconColor = active and 'onAccent' or 'text'})
        end
        self:updateQuickDevices()
    end
    self:updateClimate()
end

function Page:updateRooms()
    local home = self.home
    if self.revision == home.revision then
        return
    end
    self.revision = home.revision
    for _, room in ipairs(home.rooms) do
        local prefix = room.id .. '-'
        self.gui:set(prefix .. 'on', {checked = room.on})
        self.gui:set(prefix .. 'level', {value = room.level})
        self:show(prefix .. 'state', room.on and string.format('%d lights · %d%% · %s', room.lights, room.level, colorNames[room.color]) or 'Lights off')
        for _, entry in ipairs(Home.lightColors) do
            local selected = entry.id == room.color
            local colors = {raised = entry.color, selection = entry.color, border = selected and '#FFFFFFFF' or Style.color.line, hover = '#2FFFFFFF', pressed = '#44FFFFFF'}
            self.gui:set(prefix .. entry.id, {checked = selected, style = {colors = colors, metrics = {controlRadius = 29, controlPaddingX = 0, borderWidth = selected and 3 or 1}}})
        end
    end
end

function Page:updateSecurity()
    local home = self.home
    if self.revision ~= home.revision then
        self.revision = home.revision
        self.gui:set('alarm', {selected = home.alarm})
        self:show('locked-count', string.format('%d of %d locked', #home.locks - home:unlockedDoors(), #home.locks))
        for _, lock in ipairs(home.locks) do
            local prefix = 'lock-' .. lock.id
            self.gui:set(prefix, {checked = lock.locked})
            self.gui:set(prefix .. '-icon', {image = lock.locked and '@home-lock' or '@home-unlock', color = lock.locked and 'success' or 'accentText'})
            self:show(prefix .. '-state', lock.locked and 'Locked' or 'Unlocked')
        end
    end
    if self.activityRevision ~= home.activityRevision then
        self.activityRevision = home.activityRevision
        local rows = {}
        for index, entry in ipairs(home.activity) do
            rows[index] = ui.panel{style = Style.inset, padding = {12, 14},
                ui.row{gap = 13, icon(entry.icon, 24),
                    ui.column{gap = 2, grow = 1, ui.label{text = entry.title}, ui.label{text = entry.detail, font = 'caption', color = 'textMuted'}},
                    ui.label{text = Text.clock(entry.minute * 60), font = 'caption', color = 'textMuted'},
                },
            }
        end
        self.gui:replaceChildren('activity', rows)
    end
end

function Page:updateEnergy()
    local home = self.home
    local _, grid = home:balance()
    self:show('solar', Text.format('%.1f kW', home:solar(), 0.1))
    self:show('usage', Text.format('%.1f kW', home:consumption(), 0.1))
    self:show('battery', Text.format('%.0f%%', home.battery * 100, 1))
    self:show('grid', gridReading(grid))
end

function Page:updateDevices()
    local home, washer = self.home, self.home.washer
    if self.revision ~= home.revision then
        self.revision = home.revision
        self.gui:set('blinds', {value = home.blinds})
        self.gui:set('playback', {text = home.speaker.playing and 'Pause' or 'Play', icon = home.speaker.playing and '@home-pause' or '@home-play'})
    end
    self:show('blinds-state', Text.format('%d%% open', home.blinds, 1))
    self:show('speaker-state', home.speaker.playing and 'Playing' or 'Paused')
    self:show('volume-label', Text.format('Volume %d%%', home.speaker.volume, 1))
    local left = math.ceil(washer.left)
    self:show('washer-state', washer.running and 'Washing' or (left > 0 and 'Paused' or 'Cycle complete'))
    self:show('washer-time', left > 0 and Text.duration(left * 60) .. ' remaining' or 'Ready for a new cycle')
    self:show('washer-control', washer.running and 'Pause cycle' or (left > 0 and 'Resume cycle' or 'Start cycle'))
    if self.washProgress ~= left then
        self.washProgress = left
        self.gui:set('washer-progress', {value = 1 - left / washer.total})
    end
end

function Page:update()
    if self.id == 'overview' then
        self:updateOverview()
    elseif self.id == 'rooms' then
        self:updateRooms()
    elseif self.id == 'climate' then
        self:updateClimate()
        self:updateEnvironment()
        self:show('temperature-gap', Text.format('%+.1f °C', self.home.climate.current - self.home.climate.target, 0.1))
    elseif self.id == 'security' then
        self:updateSecurity()
    elseif self.id == 'energy' then
        self:updateEnergy()
    else
        self:updateDevices()
    end
end

return Page
