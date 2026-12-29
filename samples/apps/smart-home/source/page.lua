local haylen = require('haylen')
local ui = require('haylen.ui')

local Home = require('home')
local HomeScreen = require('screen')
local Parts = require('parts')
local Style = require('style')
local Text = require('text')

-- The pages behind the tabs of the panel, each named by the id of its tab: its function makes the content and its function with `update` in front keeps the readings.
local Page = haylen.class('HomePage', HomeScreen)

local space = Style.space

local alarms = {{id = 'off', text = 'Disarmed'}, {id = 'home', text = 'Home'}, {id = 'away', text = 'Away'}}
local alarmStates = {
    off = {tone = 'neutral', text = 'The alarm is off'},
    home = {tone = 'green', text = 'Armed, someone is home'},
    away = {tone = 'green', text = 'Armed, everyone is away'},
}

Page.updates = {scenes = 'updateScenes', rooms = 'updateRooms', climate = 'updateClimate', security = 'updateSecurity', energy = 'updateEnergy', devices = 'updateDevices'}

function Page:init(id, home)
    HomeScreen.init(self, home)
    self.id = id
    self.day = Home.daysShown
end

function Page:content()
    return ui.column{gap = space.l, padding = {0, 0, space.xl, 0}, alignItems = 'stretch', self[self.id](self)}
end

function Page:update()
    if self:readingsMoved() then
        self[Page.updates[self.id]](self)
    end
end

-- Two cards or more side by side, which wrap under each other on a narrow screen.
function Page.columns(...)
    return ui.row{gap = space.l, lineGap = space.l, wrap = true, alignItems = 'stretch', ...}
end

function Page.stat(id, text, icon, tone)
    return Parts.card{gap = space.m,
        Parts.disc(icon, tone),
        ui.column{gap = 2, Parts.figure(id, 'title'), Parts.caption(text)},
    }
end

function Page:scenes()
    local cards = {}
    for index, id in ipairs(Home.sceneOrder) do
        local scene, lit = Home.scenes[id], 0
        for _, room in ipairs(self.home.rooms) do
            if scene.rooms[room.id] > 0 then
                lit = lit + room.lights
            end
        end
        cards[index] = Parts.tile{id = 'scene-' .. id, icon = scene.icon, iconSize = 40, text = scene.text, label = scene.text .. ' scene', role = 'button', grow = 1, height = 220, padding = space.xl,
            state = true, onClick = function() self.home:applyScene(id) end}
        self.sceneDetails = self.sceneDetails or {}
        self.sceneDetails[id] = string.format('%s · %.1f°', lit == 0 and 'Lights off' or lit .. ' lights', scene.target)
    end
    return Page.columns(
        ui.column{grow = 1, minWidth = 440, gap = space.l,
            ui.row{gap = space.l, cards[1], cards[2]},
            ui.row{gap = space.l, cards[3], cards[4]},
        },
        ui.stack{grow = 1.1, minWidth = 440, minHeight = 384,
            ui.image{image = 'images/penthouse.webp', fit = 'cover', anchor = 'stretch', anchorTo = 'parent', radius = Style.radius.card, accessibilityHidden = true},
            ui.panel{anchor = 'stretch', anchorTo = 'parent', padding = 0, accessibilityHidden = true, style = {background = {gradient = 'linear', angle = math.pi / 2, stops = {{color = '#00101316', at = 0.45}, {color = '#E6101316', at = 1}}}}},
            ui.column{anchor = 'stretchBottom', anchorTo = 'parent', margin = {0, space.xl, space.xl, space.xl}, gap = 2,
                ui.label{id = 'current-scene', text = '', font = 'title'},
                ui.label{id = 'scene-status', text = '', font = 'caption'},
            },
        }
    )
end

function Page:updateScenes()
    if not self:homeChanged() then
        return
    end
    local home = self.home
    for _, id in ipairs(Home.sceneOrder) do
        Parts.setTile(self.gui, 'scene-' .. id, id == home.scene, self.sceneDetails[id])
    end
    self:show('current-scene', home:sceneText())
    self:show('scene-status', string.format('%d lights on · %d%% blinds open · %.1f °C', home:lightsOn(), home.blinds, home.climate.target))
end

-- A lamp of the color picker: a disc of the color with a ring around the chosen one.
function Page:swatch(room, entry)
    return ui.column{gap = space.s, alignItems = 'center', grow = 1,
        ui.button{id = room.id .. '-' .. entry.id, width = 60, height = 60, accessibilityLabel = room.text .. ' ' .. entry.text:lower() .. ' light', accessibilityRole = 'radioButton',
            style = {
                radius = Style.radius.full, background = entry.color, border = {width = 14, color = Style.color.card},
                hovered = {background = entry.color}, pressed = {background = entry.color, transform = {scale = 0.94}},
                checked = {background = entry.color, border = {width = 8, color = Style.color.card}, outline = {width = 3, color = Style.color.ink, offset = -3}},
                ['checked.hovered'] = {background = entry.color}, ['checked.pressed'] = {background = entry.color},
            },
            onClick = function() self.home:setRoomColor(room, entry.id) end},
        ui.label{text = entry.text, font = 'caption', color = 'textMuted', accessibilityHidden = true},
    }
end

function Page:roomCard(room)
    local prefix, home, swatches = room.id .. '-', self.home, {}
    for index, entry in ipairs(Home.lightColors) do
        swatches[index] = self:swatch(room, entry)
    end
    return Parts.card{
        ui.row{gap = space.l,
            Parts.disc(room.icon, 'neutral', prefix .. 'disc'),
            ui.column{gap = 2, grow = 1, ui.label{text = room.text, font = 'heading'}, Parts.caption('', prefix .. 'state')},
            ui.toggle{id = prefix .. 'on', accessibilityLabel = room.text .. ' lights', checked = room.on, onChange = function(event) home:setRoomPower(room, event.checked) end},
        },
        ui.slider{id = prefix .. 'level', min = 0, max = 100, step = 1, value = room.level, align = 'stretch', accessibilityLabel = room.text .. ' brightness', onChange = function(event) home:setRoomLevel(room, event.value) end},
        ui.row{gap = space.s, children = swatches},
    }
end

function Page:rooms()
    local cards = {}
    for index, room in ipairs(self.home.rooms) do
        cards[index] = self:roomCard(room)
    end
    return ui.column{gap = space.l,
        Parts.card{
            ui.row{gap = space.l,
                Parts.disc('bulb', 'amber', 'lights-disc'),
                ui.column{gap = 2, grow = 1, ui.label{text = 'All lights', font = 'heading'}, Parts.caption('', 'lights-state')},
                ui.button{id = 'lights-off', text = 'Off', minWidth = 96, accessibilityLabel = 'Turn every light off', onClick = function() self.home:setEveryLight(false) end},
                ui.button{id = 'lights-on', text = 'On', minWidth = 96, accessibilityLabel = 'Turn every light on', onClick = function() self.home:setEveryLight(true) end},
            },
        },
        ui.grid{columns = 2, minColumnWidth = 440, gap = space.l, alignItems = 'stretch', children = cards},
    }
end

function Page:updateRooms()
    if not self:homeChanged() then
        return
    end
    local on, all = self.home:lightsOn(), 0
    for _, room in ipairs(self.home.rooms) do
        all = all + room.lights
        local prefix, name, color = room.id .. '-', nil, nil
        for _, entry in ipairs(Home.lightColors) do
            local chosen = entry.id == room.color
            self:show(prefix .. entry.id, chosen, 'checked')
            if chosen then
                name, color = entry.text, entry.color
            end
        end
        self:show(prefix .. 'on', room.on, 'checked')
        self:show(prefix .. 'level', room.level, 'value')
        self:show(prefix .. 'state', room.on and string.format('%d lights · %d%% · %s', room.lights, room.level, name) or 'Lights off')
        Parts.setDisc(self.gui, prefix .. 'disc', room.icon, room.on and 'amber' or 'neutral')
        self.gui:set(prefix .. 'level', {style = {fill = {background = room.on and color or Style.color.muted}}})
    end
    self:show('lights-state', string.format('%d of %d on', on, all))
    self:show('lights-off', on > 0, 'enabled')
    self:show('lights-on', on < all, 'enabled')
    Parts.setDisc(self.gui, 'lights-disc', 'bulb', on > 0 and 'amber' or 'neutral')
end

function Page:climate()
    return Page.columns(
        Parts.card{grow = 1.2, minWidth = 440, justify = 'center', Parts.thermostat(self.home, 430)},
        ui.column{grow = 1, minWidth = 440, gap = space.l,
            Parts.card{gap = space.s,
                Parts.title('Conditions'),
                Parts.row{icon = 'thermostat', tone = 'orange', text = 'Indoor', detail = 'Living room sensor', trail = Parts.figure('room-indoor', 'heading')},
                ui.divider{},
                Parts.row{icon = 'drop', tone = 'blue', text = 'Humidity', detail = 'Comfortable from 40% to 60%', trail = Parts.figure('humidity', 'heading')},
                ui.divider{},
                Parts.row{icon = 'cloud', tone = 'neutral', text = 'Outdoor', detail = 'North side of the house', trail = Parts.figure('outdoor', 'heading')},
            },
            Parts.card{grow = 1, gap = space.xs, justify = 'center',
                Parts.caption('From the room to the target'),
                Parts.figure('temperature-gap'),
                Parts.caption('', 'climate-advice'),
            },
        }
    )
end

function Page:updateClimate()
    local climate = self.home.climate
    local difference = climate.target - climate.current
    self:updateThermostat()
    self:show('room-indoor', Text.format('%.1f °C', climate.current, 0.1))
    self:show('outdoor', Text.format('%.1f °C', self.home:outdoorTemperature(), 0.1))
    self:show('humidity', Text.format('%d%%', climate.humidity, 1))
    self:show('temperature-gap', Text.format('%+.1f °C', difference, 0.1))

    local advice = 'The climate is off'
    if climate.mode ~= 'off' then
        local minutes = math.ceil(math.abs(difference) / 0.02 / 5) * 5
        local idle = (climate.mode == 'heat' and difference <= 0) or (climate.mode == 'cool' and difference >= 0) or math.abs(difference) < 0.1
        advice = idle and (climate.mode == 'cool' and 'The room is cool enough' or 'The room is warm enough') or 'About ' .. Text.duration(minutes * 60) .. ' at this pace'
    end
    self:show('climate-advice', advice)
end

function Page:security()
    local home, locks = self.home, {}
    for index, lock in ipairs(home.locks) do
        locks[#locks + 1] = index > 1 and ui.divider{} or nil
        locks[#locks + 1] = Parts.row{id = 'lock-' .. lock.id, icon = 'lock', tone = 'green', text = lock.text,
            trail = ui.toggle{id = 'lock-' .. lock.id, checked = lock.locked, accessibilityLabel = lock.text .. ' locked', onChange = function(event)
                lock.locked = event.checked
                home:customize()
            end},
        }
    end
    return Page.columns(
        ui.column{grow = 1, minWidth = 440, gap = space.l,
            Parts.card{
                ui.row{gap = space.l,
                    Parts.disc('shield', 'neutral', 'alarm-disc'),
                    ui.column{gap = 2, grow = 1, ui.label{text = 'Alarm', font = 'heading'}, Parts.caption('', 'alarm-state')},
                },
                Parts.segments{id = 'alarm', items = alarms, selected = home.alarm, accessibilityLabel = 'Alarm mode', onChange = function(event)
                    home.alarm = event.selected
                    home:customize()
                end},
            },
            Parts.card{grow = 1, gap = space.s,
                Parts.title('Doors', ui.label{id = 'locked-count', text = '', font = 'caption', color = 'textMuted'}),
                ui.column{gap = space.s, children = locks},
            },
        },
        Parts.card{grow = 1, minWidth = 440, gap = space.s,
            Parts.title('Entry activity'),
            ui.column{id = 'activity', gap = space.s},
        }
    )
end

function Page:updateSecurity()
    local home = self.home
    if self:homeChanged() then
        self:show('alarm', home.alarm, 'selected')
        self:show('alarm-state', alarmStates[home.alarm].text)
        Parts.setDisc(self.gui, 'alarm-disc', 'shield', alarmStates[home.alarm].tone)
        self:show('locked-count', string.format('%d of %d locked', #home.locks - home:unlockedDoors(), #home.locks))
        for _, lock in ipairs(home.locks) do
            local id = 'lock-' .. lock.id
            self:show(id, lock.locked, 'checked')
            self:show(id .. '-state', lock.locked and 'Locked' or 'Unlocked')
            Parts.setDisc(self.gui, id .. '-disc', lock.locked and 'lock' or 'unlock', lock.locked and 'green' or 'amber')
        end
    end
    if self.activityRevision ~= home.activityRevision then
        self.activityRevision = home.activityRevision
        local rows = {}
        for index, entry in ipairs(home.activity) do
            rows[#rows + 1] = index > 1 and ui.divider{} or nil
            rows[#rows + 1] = Parts.row{icon = entry.icon, tone = index == 1 and 'amber' or 'neutral', text = entry.title, detail = entry.detail, trail = Parts.caption(Text.clock(entry.minute * 60))}
        end
        self.gui:replaceChildren('activity', rows)
    end
end

function Page:energy()
    local hours = {}
    for slot = 1, Home.slots do
        hours[slot] = Text.clock((slot - 1) * Home.slotMinutes * 60)
    end
    self.hours = hours
    return ui.column{grow = 1, gap = space.l,
        ui.grid{columns = 4, minColumnWidth = 220, gap = space.l, alignItems = 'stretch',
            Page.stat('solar', 'Solar output', 'sun', 'amber'), Page.stat('usage', 'Household use', 'energy', 'blue'),
            Page.stat('battery', 'Battery charge', 'battery', 'green'), Page.stat('grid', 'Grid exchange', 'devices', 'neutral'),
        },
        ui.row{grow = 1, gap = space.l, lineGap = space.l, wrap = true, alignItems = 'stretch',
            Parts.card{grow = 1, minWidth = 440,
                Parts.title('This week'),
                Parts.week(320, function(day)
                    self.day = day
                    self:updateWeek(day)
                end),
            },
            Parts.card{grow = 1.2, minWidth = 440,
                Parts.title('Today in kilowatts'),
                ui.chart{id = 'power', grow = 1, minHeight = 300, axes = true, legend = true, min = 0, max = 8, lineWidth = 3, decimals = 1, labels = hours,
                    accessibilityLabel = 'Solar output and household use over the day', series = self:powerSeries(), style = {plot = {background = '#00000000', padding = {space.m, 0, space.s, 0}}}},
                ui.divider{},
                Parts.loads(),
            },
        },
    }
end

-- The sun of the whole day and the use of the home up to now, a value for every slot of the day.
function Page:powerSeries()
    local home, used = self.home, {}
    for slot = 1, math.floor(home:dayShare() * Home.slots) + 1 do
        used[slot] = home.usage[slot]
    end
    return {
        {id = 'solar', type = 'area', text = 'Solar output', color = Style.color.amber, values = home.solarCurve},
        {id = 'used', type = 'line', text = 'Household use', color = Style.color.blue, values = used},
    }
end

function Page:updateEnergy()
    local home = self.home
    local _, grid = home:balance()
    self:show('solar', Text.format('%.1f kW', home:solar(), 0.1))
    self:show('usage', Text.format('%.1f kW', home:consumption(), 0.1))
    self:show('battery', Text.format('%d%%', home.battery * 100, 1))
    self:show('grid', math.abs(grid) < 0.05 and 'Balanced' or Text.format(grid < 0 and '%.1f kW out' or '%.1f kW in', math.abs(grid), 0.1))
    self:updateWeek(self.day)
    self:updateLoads()

    local slot = math.floor(home:dayShare() * Home.slots)
    if self.slot ~= slot then
        self.slot = slot
        self.gui:set('power', {series = self:powerSeries()})
    end
end

function Page:devices()
    local home = self.home
    return Page.columns(
        Parts.card{grow = 1, minWidth = 390,
            Parts.title('Speaker'),
            ui.row{height = 200, justify = 'center', ui.image{image = 'icons/track.svg', width = 184, height = 184, radius = Style.radius.tile, accessibilityHidden = true}},
            ui.column{gap = 2, ui.label{text = 'Courtyard', font = 'heading'}, Parts.caption('', 'speaker-state')},
            ui.row{gap = space.m, Parts.icon('speaker', 28, 'textMuted'),
                ui.slider{id = 'volume', min = 0, max = 100, step = 1, value = home.speaker.volume, grow = 1, accessibilityLabel = 'Speaker volume', onChange = function(event) home.speaker.volume = event.value end},
                ui.label{id = 'volume-label', text = '', font = 'caption', color = 'textMuted', width = 48, textAlign = 'end'},
            },
            ui.spacer{grow = 1},
            ui.button{id = 'playback', text = 'Play', icon = Parts.image('play'), iconColor = 'onAccent', variant = 'primary', align = 'stretch', onClick = function() home:togglePlayback() end},
        },
        Parts.card{grow = 1, minWidth = 390,
            Parts.title('Blinds'),
            ui.blindsWindow{id = 'window', height = 200, open = home.blinds, accessibilityHidden = true},
            ui.column{gap = 2, ui.label{text = 'Living room', font = 'heading'}, Parts.caption('', 'blinds-state')},
            ui.slider{id = 'blinds', min = 0, max = 100, step = 5, value = home.blinds, align = 'stretch', accessibilityLabel = 'Blinds position', onChange = function(event) home:setBlinds(event.value) end},
            ui.spacer{grow = 1},
            ui.row{gap = space.m,
                ui.button{id = 'blinds-close', text = 'Close', grow = 1, accessibilityLabel = 'Close blinds', onClick = function() home:setBlinds(0) end},
                ui.button{id = 'blinds-open', text = 'Open', grow = 1, accessibilityLabel = 'Open blinds', onClick = function() home:setBlinds(100) end},
            },
        },
        Parts.card{grow = 1, minWidth = 390,
            Parts.title('Laundry'),
            ui.row{height = 200, justify = 'center',
                ui.stack{width = 184, height = 184,
                    ui.circularProgress{id = 'washer-progress', value = 0, size = 184, thickness = 14, accessibilityLabel = 'Wash cycle progress', style = {colors = {accent = Style.color.violet}}},
                    Parts.icon('washer', 64, 'text'),
                    alignItems = 'center',
                },
            },
            ui.column{gap = 2, ui.label{id = 'washer-state', text = '', font = 'heading'}, Parts.caption('', 'washer-time')},
            ui.spacer{grow = 1},
            ui.button{id = 'washer-control', text = 'Pause cycle', align = 'stretch', onClick = function() home:toggleWasher() end},
        }
    )
end

function Page:updateDevices()
    local home, washer, speaker = self.home, self.home.washer, self.home.speaker
    self:show('window', home.blinds, 'open')
    self:show('blinds', home.blinds, 'value')
    self:show('blinds-state', home.blinds == 0 and 'Closed' or string.format('%d%% open', home.blinds))
    self:show('blinds-close', home.blinds > 0, 'enabled')
    self:show('blinds-open', home.blinds < 100, 'enabled')
    self:show('playback', speaker.playing and 'Pause' or 'Play')
    self:show('playback', Parts.image(speaker.playing and 'pause' or 'play'), 'icon')
    self:show('speaker-state', speaker.playing and 'Playing' or 'Paused')
    self:show('volume-label', Text.format('%d%%', speaker.volume, 1))

    local left = math.ceil(washer.left)
    self:show('washer-state', washer.running and 'Washing' or (left > 0 and 'Paused' or 'Cycle complete'))
    self:show('washer-time', left > 0 and Text.duration(left * 60) .. ' remaining' or 'Ready for a new cycle')
    self:show('washer-control', washer.running and 'Pause cycle' or (left > 0 and 'Resume cycle' or 'Start cycle'))
    self:show('washer-progress', 1 - left / washer.total, 'value')
end

return Page
