local haylen = require('haylen')
local ui = require('haylen.ui')

local Home = require('home')
local HomeScreen = require('screen')
local Parts = require('parts')
local Style = require('style')
local Text = require('text')

-- The first page of the panel: the house with its scenes and devices, the climate with the doors and the laundry, and the energy with the sun and the weather, in columns that wrap under each other on a narrow screen.
local Overview = haylen.class('HomeOverview', HomeScreen)

local space = Style.space

function Overview:init(home, navigate)
    HomeScreen.init(self, home)
    self.id, self.navigate = 'overview', navigate
    self.day = Home.daysShown
end

function Overview:hero()
    return ui.stack{grow = 1, minHeight = 300,
        ui.image{image = 'images/penthouse.webp', fit = 'cover', anchor = 'stretch', anchorTo = 'parent', radius = Style.radius.card, accessibilityLabel = 'The living room of Atrium House at dusk'},
        ui.panel{anchor = 'stretch', anchorTo = 'parent', padding = 0, accessibilityHidden = true, style = {background = {gradient = 'linear', angle = math.pi / 2, stops = {{color = '#66101316', at = 0}, {color = '#00101316', at = 0.35}, {color = '#33101316', at = 0.55}, {color = '#E6101316', at = 1}}}}},
        ui.row{anchor = 'stretchTop', anchorTo = 'parent', margin = {space.xl, space.xl, 0, space.xl}, gap = space.m,
            ui.label{id = 'clock', text = '', font = 'heading', wrap = false},
            ui.spacer{grow = 1},
            Parts.icon(self.home:weather(0).icon, 28, 'text', 'weather-now'),
            ui.label{id = 'outdoor', text = '', font = 'heading', wrap = false},
        },
        ui.row{anchor = 'stretchBottom', anchorTo = 'parent', margin = {0, space.xl, space.xl, space.xl}, gap = space.l,
            ui.column{grow = 1, gap = 2,
                ui.label{text = 'Atrium House', font = 'title', wrap = false, minScale = 0.75},
                ui.label{id = 'active-scene', text = '', font = 'caption', wrap = false, minScale = 0.8},
            },
            ui.button{icon = Parts.image('sofa'), variant = 'primary', iconColor = 'onAccent', width = 60, height = 60, style = {radius = Style.radius.full}, accessibilityLabel = 'Open living room controls', onClick = function() self.navigate('rooms') end},
        },
    }
end

function Overview:scenes()
    local tiles = {}
    for index, id in ipairs(Home.sceneOrder) do
        local scene = Home.scenes[id]
        tiles[index] = Parts.tile{id = 'scene-' .. id, icon = scene.icon, iconSize = 28, text = scene.short, label = scene.text .. ' scene', role = 'button', height = 96, grow = 1, padding = {14, 6}, center = true,
            onClick = function() self.home:applyScene(id) end}
    end
    return Parts.card{gap = space.s,
        Parts.title('Scenes', Parts.link('Open scenes', function() self.navigate('scenes') end)),
        ui.row{gap = space.m, children = tiles},
    }
end

function Overview:devices()
    local home = self.home
    local function tile(id, icon, text, label, action)
        return Parts.tile{id = 'tile-' .. id, icon = icon, text = text, label = label, state = true, grow = 1, minWidth = 150, onClick = action}
    end
    -- The tiles wrap in pairs, so they stand in one line or two by two and none is left alone.
    return Parts.card{gap = space.s,
        Parts.title('Quick controls', Parts.link('Open all devices', function() self.navigate('devices') end)),
        ui.row{gap = space.m, lineGap = space.m, wrap = true,
            ui.row{grow = 1, minWidth = 312, gap = space.m,
                tile('lights', 'bulb', 'Lights', 'Toggle living room lights', function()
                    local living = home:room('living')
                    home:setRoomPower(living, not living.on)
                end),
                tile('climate', 'thermostat', 'Climate', 'Toggle climate', function() home:toggleClimate() end),
            },
            ui.row{grow = 1, minWidth = 312, gap = space.m,
                tile('blinds', 'blinds', 'Blinds', 'Toggle blinds', function() home:setBlinds(home.blinds > 0 and 0 or 100) end),
                tile('audio', 'speaker', 'Sound', 'Toggle speaker', function() home:togglePlayback() end),
            },
        },
    }
end

function Overview:music()
    local home, speaker = self.home, self.home.speaker
    return Parts.card{gap = space.s,
        ui.row{gap = space.l,
            ui.image{image = 'icons/track.svg', width = 72, height = 72, radius = 14, accessibilityHidden = true},
            ui.column{grow = 1, gap = 2, ui.label{text = 'Courtyard', font = 'heading'}, Parts.caption('', 'audio-state')},
            ui.button{variant = 'primary', id = 'audio-toggle', icon = Parts.image('play'), iconColor = 'onAccent', width = 60, height = 60, style = {radius = Style.radius.full}, onClick = function() home:togglePlayback() end},
        },
        ui.slider{id = 'track-cursor', value = speaker.cursor, min = 0, max = speaker.length, step = 0.1, align = 'stretch', height = 44, accessibilityLabel = 'Track position',
            style = {metrics = {sliderTrackHeight = 6, sliderKnobSize = 20}, fill = {background = 'text'}},
            onChange = function(event) speaker.seek = event.value end},
        ui.row{justify = 'spaceBetween', Parts.caption('', 'elapsed'), Parts.caption(Text.timestamp(speaker.length))},
    }
end

function Overview:climate()
    return Parts.card{gap = space.s,
        Parts.title('Thermostat', Parts.link('Open climate details', function() self.navigate('climate') end)),
        Parts.thermostat(self.home, 340),
    }
end

function Overview:status()
    return Parts.card{grow = 1, gap = space.s, justify = 'center',
        Parts.row{id = 'doors', icon = 'lock', tone = 'green', text = 'Doors', trail = Parts.link('Open the doors and the alarm', function() self.navigate('security') end)},
        ui.divider{},
        Parts.row{id = 'laundry', icon = 'washer', tone = 'neutral', text = 'Laundry', trail = ui.label{id = 'laundry-left', text = '', font = 'button', wrap = false}},
        ui.divider{},
        Parts.row{id = 'power', icon = 'battery', tone = 'green', text = 'Home battery', trail = ui.label{id = 'battery', text = '', font = 'button', wrap = false}},
    }
end

function Overview:energy()
    return Parts.card{
        Parts.title('Energy use', Parts.link('Open energy details', function() self.navigate('energy') end)),
        Parts.week(296, function(day)
            self.day = day
            self:updateWeek(day)
        end),
        ui.divider{},
        Parts.loads(),
    }
end

function Overview:weather()
    local days = {}
    for index = 1, 3 do
        days[index] = ui.column{grow = 1, gap = space.xs, alignItems = 'center',
            Parts.caption('', 'forecast-day-' .. index),
            ui.icon{id = 'forecast-icon-' .. index, image = Parts.image('cloud'), size = 34, color = 'text', accessibilityHidden = true},
            ui.label{id = 'forecast-range-' .. index, text = '', font = 'caption', wrap = false},
        }
    end
    return Parts.card{grow = 1,
        ui.sunPath{id = 'sun', grow = 1, minHeight = 76, accessibilityLabel = 'The way of the sun from sunrise to sunset'},
        ui.row{justify = 'spaceBetween', gap = space.s, Parts.caption('Sunrise ' .. Text.clock(Home.sunrise * 60)), Parts.caption('Sunset ' .. Text.clock(Home.sunset * 60))},
        ui.divider{},
        ui.row{gap = space.s, children = days},
    }
end

-- The row fills the page, and one card of each column grows, so the columns end on one line.
function Overview:content()
    return ui.row{gap = space.l, lineGap = space.l, wrap = true, alignItems = 'stretch', padding = {0, 0, space.l, 0},
        ui.column{grow = 1.1, minWidth = 410, gap = space.l, self:hero(), self:scenes(), self:devices()},
        ui.column{grow = 0.95, minWidth = 388, gap = space.l, self:climate(), self:status(), self:music()},
        ui.column{grow = 1.1, minWidth = 410, gap = space.l, self:energy(), self:weather()},
    }
end

function Overview:updateWeather()
    local home = self.home
    self:show('clock', Text.clock(home.minute * 60))
    self:show('outdoor', Text.format('%d°', home:outdoorTemperature(), 1))
    local minute = home.minute % Home.minutesPerDay
    self:show('sun', math.floor((minute - Home.sunrise) / (Home.sunset - Home.sunrise) * 200) / 200, 'share')

    local day = math.floor(home.minute / Home.minutesPerDay)
    if self.weatherDay == day then
        return
    end
    self.weatherDay = day
    self:show('weather-now', Parts.image(home:weather(0).icon), 'image')
    for index = 1, 3 do
        local forecast, weekday = home:weather(index)
        self:show('forecast-icon-' .. index, Parts.image(forecast.icon), 'image')
        self:show('forecast-day-' .. index, index == 1 and 'Tomorrow' or weekday)
        self:show('forecast-range-' .. index, string.format('%d° / %d°', forecast.mean + forecast.swing, forecast.mean - forecast.swing))
    end
end

function Overview:updateDevices()
    local home, speaker = self.home, self.home.speaker
    local living, locked = home:room('living'), #home.locks - home:unlockedDoors()
    for _, id in ipairs(Home.sceneOrder) do
        Parts.setTile(self.gui, 'scene-' .. id, id == home.scene)
    end
    Parts.setTile(self.gui, 'tile-lights', living.on, living.on and string.format('%d%%', living.level) or 'Off')
    Parts.setTile(self.gui, 'tile-climate', home.climate.mode ~= 'off', home.climate.mode ~= 'off' and Text.format('%.1f°', home.climate.target, 0.1) or 'Off')
    Parts.setTile(self.gui, 'tile-blinds', home.blinds > 0, home.blinds > 0 and string.format('%d%% open', home.blinds) or 'Closed')
    Parts.setTile(self.gui, 'tile-audio', speaker.playing, speaker.playing and 'Playing' or 'Paused')

    self:show('active-scene', string.format('%s · %d lights on', home:sceneText(), home:lightsOn()))
    self:show('doors-state', string.format('%d of %d locked', locked, #home.locks))
    Parts.setDisc(self.gui, 'doors-disc', locked == #home.locks and 'lock' or 'unlock', locked == #home.locks and 'green' or 'amber')
    self:show('audio-state', speaker.playing and 'Playing' or 'Paused')
    self:show('audio-toggle', Parts.image(speaker.playing and 'pause' or 'play'), 'icon')
    self:show('audio-toggle', speaker.playing and 'Pause Courtyard' or 'Play Courtyard', 'accessibilityLabel')
end

function Overview:update()
    local home, speaker, washer = self.home, self.home.speaker, self.home.washer
    if self:homeChanged() then
        self:updateDevices()
    end
    self:show('track-cursor', math.floor(speaker.cursor * 10) * 0.1, 'value')
    if not self:readingsMoved() then
        return
    end

    self:updateWeather()
    self:updateThermostat()
    self:updateWeek(self.day)
    self:updateLoads()
    self:show('laundry-state', washer.running and 'Washing' or (washer.left > 0 and 'Paused' or 'Ready'))
    self:show('laundry-left', washer.left > 0 and Text.duration(math.ceil(washer.left) * 60) or '')
    self:show('battery', Text.format('%d%%', home.battery * 100, 1))
    self:show('power-state', home:batteryText())
    self:show('elapsed', Text.timestamp(speaker.cursor))
end

return Overview
