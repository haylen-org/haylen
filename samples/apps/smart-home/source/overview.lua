local haylen = require('haylen')
local ui = require('haylen.ui')

local Home = require('home')
local Style = require('style')
local Text = require('text')

local Overview = haylen.class('HomeOverview', ui.Screen)

local colors = Style.color
local playerStyle = {
    colors = {accent = '#FFD99BFF', accentStrong = '#FFAC62FA', onAccent = '#FF271639', focus = '#FFE9BFFF'},
    metrics = {controlHeight = 49, controlRadius = 24, iconSize = 24},
}
local modeLabels = {heat = 'Heating', cool = 'Cooling', auto = 'Automatic', off = 'Off'}
local dayColors = {colors.orange, colors.coral, colors.violet, colors.sky, colors.lime}
local loads = {
    {id = 'climate', text = 'Climate', icon = 'snow', color = colors.sky, maximum = 2.4},
    {id = 'laundry', text = 'Laundry', icon = 'washer', color = colors.coral, maximum = 1.4},
    {id = 'lights', text = 'Lighting', icon = 'bulb', color = colors.lime, maximum = 0.099},
    {id = 'audio', text = 'Audio', icon = 'speaker', color = colors.violet, maximum = 0.03},
}

function Overview.label(text, font, color)
    return ui.label{text = text, font = font or 'body', color = color or 'text'}
end

function Overview.icon(name, size, color)
    return ui.icon{image = '@home-' .. name, size = size, color = color and 'accentText' or nil, style = color and {colors = {accentText = color}} or nil}
end

function Overview.display(id, size, text)
    return ui.label{id = id, text = text or '', font = 'title', wrap = false, minScale = 0.7, style = {fonts = {title = {size = size, bold = true}}}}
end

function Overview.surface(properties)
    properties.style = properties.style or Style.card
    properties.padding = properties.padding or 22
    properties.gap = properties.gap or 14
    properties.alignItems = 'stretch'
    return ui.panel(properties)
end

function Overview.section(text, trail)
    return ui.row{gap = 10, ui.label{text = text, font = 'heading', grow = 1, minScale = 0.82}, trail}
end

function Overview:init(home, navigate)
    self.id, self.home, self.navigate = 'overview', home, navigate
    self.values = {}
    self.day = Home.daysShown
end

function Overview:hero()
    return ui.stack{height = 466,
        ui.image{image = '@home-artwork', fit = 'cover', radius = 28, anchor = 'stretch', anchorTo = 'parent', accessibilityLabel = 'Atrium House living room at dusk'},
        ui.image{image = '@home-shade', fit = 'fill', radius = 28, anchor = 'stretch', anchorTo = 'parent', accessibilityHidden = true},
        ui.row{
            anchor = 'stretchBottom', anchorTo = 'parent', margin = {0, 22, 24, 22}, gap = 14,
            ui.button{icon = '@home-sofa', variant = 'primary', width = 67, height = 67, accessibilityLabel = 'Open living room controls',
                style = {colors = {accent = '#FFFF9F56', onAccent = '#FF2E170A'}, metrics = {controlRadius = 33, iconSize = 29}},
                iconColor = 'onAccent', onClick = function() self.navigate('rooms') end},
            ui.column{grow = 1, gap = 3,
                ui.label{text = 'Atrium House', font = 'heading', wrap = false, minScale = 0.75},
                ui.label{id = 'active-scene', text = '', font = 'caption', color = 'textMuted', wrap = false, minScale = 0.84},
            },
            ui.button{text = 'Scenes', icon = '@home-chevron', justify = 'center', variant = 'toolbar', accessibilityLabel = 'Open scenes', onClick = function() self.navigate('scenes') end},
        },
    }
end

function Overview.loadMeter(item)
    return ui.row{gap = 11, height = 59,
        ui.panel{
            width = 51, height = 51, padding = 8,
            style = {colors = {panel = '#FF30384A'}, metrics = {panelRadius = 25}},
            ui.row{justify = 'center', grow = 1, Overview.icon(item.icon, 27, item.color)},
        },
        ui.column{gap = 3, grow = 1,
            ui.row{gap = 8, Overview.label(item.text, 'caption'), ui.label{id = 'power-' .. item.id, text = '', font = 'caption', color = 'textMuted', grow = 1, textAlign = 'end'}},
            ui.progress{id = 'meter-' .. item.id, value = 0, height = 7, accessibilityHidden = true, style = {colors = {accent = item.color}}},
        },
    }
end

function Overview:energy()
    local choices = {}
    for index = 1, Home.daysShown do
        choices[index] = ui.button{id = 'day-' .. index, variant = 'toolbar', height = 54, grow = 1, minWidth = 42,
            style = {colors = {selection = '#FF363E50', text = dayColors[index]}, metrics = {controlPaddingX = 5}},
            onClick = function()
                self.day = index
                self:updateEnergy()
            end,
        }
    end
    return Overview.surface{
        minHeight = 609, gap = 14,
        Overview.section('Energy use', ui.button{icon = '@home-chevron', variant = 'icon', accessibilityLabel = 'Open energy details', onClick = function() self.navigate('energy') end}),
        ui.row{gap = 13, ui.label{id = 'energy-caption', text = '', font = 'caption', color = 'textMuted', grow = 1},
            ui.label{id = 'energy-total', text = '', font = 'heading'}},
        Overview.surface{style = Style.inset, padding = {15, 13, 8, 13}, gap = 7,
            ui.image{image = '@home-week', height = 269, fit = 'fill', align = 'stretch', accessibilityLabel = 'Household energy use over five days'},
            ui.row{gap = 4, children = choices},
        },
        ui.grid{columns = 2, minColumnWidth = 144, gap = 13,
            Overview.loadMeter(loads[1]), Overview.loadMeter(loads[2]),
            Overview.loadMeter(loads[3]), Overview.loadMeter(loads[4]),
        },
    }
end

function Overview:weather()
    local forecasts = {}
    for index = 1, 3 do
        local forecast = self.home:weather(index)
        forecasts[index] = ui.row{gap = 10, height = 76,
            ui.icon{id = 'weather-icon-' .. index, image = '@home-' .. forecast.icon, size = 44, accessibilityHidden = true},
            ui.column{grow = 1, gap = 3,
                ui.label{id = 'weather-day-' .. index, text = '', font = 'caption', color = 'textMuted'},
                ui.label{id = 'weather-kind-' .. index, text = '', font = 'body'},
            },
            ui.label{id = 'weather-range-' .. index, text = '', font = 'caption', wrap = false},
        }
    end
    local today = self.home:weather(0)
    return Overview.surface{
        minHeight = 534, gap = 14,
        Overview.section('Weather', ui.label{id = 'clock', text = '', font = 'caption', color = 'textMuted'}),
        ui.row{gap = 15, minHeight = 147,
            ui.icon{id = 'weather-now', image = '@home-' .. today.icon, size = 105, accessibilityHidden = true},
            ui.column{grow = 1, gap = 2,
                Overview.display('outdoor', 63),
                ui.label{id = 'condition', text = '', font = 'caption', color = 'textMuted'},
            },
        },
        Overview.surface{style = Style.inset, padding = {19, 13}, gap = 6, forecasts[1], ui.divider{}, forecasts[2], ui.divider{}, forecasts[3]},
    }
end

function Overview:sun()
    return Overview.surface{
        gap = 8,
        Overview.section('Daylight'),
        ui.image{image = '@home-solar-path', fit = 'fill', height = 102, align = 'stretch', accessibilityLabel = 'The sun’s path between sunrise and sunset'},
        ui.row{justify = 'spaceBetween', gap = 8, Overview.label('Sunrise ' .. Text.clock(Home.sunrise * 60), 'caption', 'textMuted'), Overview.label('Sunset ' .. Text.clock(Home.sunset * 60), 'caption', 'textMuted')},
    }
end

function Overview.sensor(id, name, color, symbol)
    return ui.row{gap = 9, height = 58,
        Overview.icon(symbol, 26, color),
        ui.column{gap = 1, ui.label{id = id, text = '', font = 'heading', wrap = false}, Overview.label(name, 'caption', 'textMuted')},
    }
end

function Overview:sensors()
    return Overview.surface{style = Style.inset, padding = {16, 19, 16, 19}, gap = 12,
        ui.grid{columns = 2, minColumnWidth = 110, gap = 9,
            Overview.sensor('indoor', 'Indoor temperature', colors.coral, 'thermostat'),
            Overview.sensor('humidity', 'Humidity', colors.sky, 'drop'),
            Overview.sensor('battery', 'Battery', colors.violet, 'battery'),
            Overview.sensor('lighting', 'Lights on', colors.orange, 'bulb'),
        },
    }
end

function Overview:music()
    local speaker = self.home.speaker
    return Overview.surface{
        style = Style.inset, padding = {15, 17, 14, 17}, gap = 4,
        ui.row{gap = 12,
            ui.image{image = '@home-track', width = 61, height = 61, radius = 11, accessibilityHidden = true},
            ui.column{grow = 1, gap = 2, Overview.label('Courtyard', 'body'), ui.label{id = 'audio-state', text = '', font = 'caption', color = 'textMuted'}},
            ui.button{variant = 'primary', id = 'audio-toggle', icon = '@home-play', style = playerStyle, iconColor = 'onAccent', width = 49, height = 49,
                onClick = function()
                    speaker.playing = not speaker.playing
                    self.home:customize()
                end},
        },
        ui.slider{id = 'track-cursor', value = speaker.cursor, min = 0, max = speaker.length, step = 0.1, align = 'stretch',
            accessibilityLabel = 'Track position',
            style = {colors = playerStyle.colors, metrics = {controlHeight = 40, sliderTrackHeight = 5, sliderKnobSize = 17}},
            onChange = function(event) speaker.seek = event.value end},
        ui.row{justify = 'spaceBetween', ui.label{id = 'elapsed', text = '', font = 'caption', color = 'textMuted'}, Overview.label(Text.timestamp(speaker.length), 'caption', 'textMuted')},
    }
end

function Overview:thermostat()
    local home = self.home
    local function adjust(name, symbol, amount)
        return ui.button{icon = '@home-' .. symbol, width = 58, height = 55, accessibilityLabel = name, onClick = function() home:adjustTemperature(amount) end}
    end
    return Overview.surface{
        style = Style.group, padding = {16, 17, 18, 17}, gap = 10,
        Overview.section('Temperature', ui.row{gap = 5,
            ui.button{id = 'heat', icon = '@home-heat', variant = 'toolbar', width = 53, height = 51, accessibilityLabel = 'Heat mode', onClick = function() home:setClimateMode('heat') end},
            ui.button{id = 'cool', icon = '@home-snow', variant = 'toolbar', width = 53, height = 51, accessibilityLabel = 'Cool mode', onClick = function() home:setClimateMode('cool') end},
            ui.button{id = 'auto', text = 'Auto', variant = 'toolbar', height = 51, accessibilityLabel = 'Automatic climate mode', onClick = function() home:setClimateMode('auto') end},
        }),
        ui.divider{},
        ui.row{justify = 'spaceBetween',
            ui.label{id = 'mode', text = '', font = 'caption', color = 'accentText'},
            ui.label{id = 'indoor-pill', text = '', font = 'caption', color = 'textMuted'},
        },
        ui.row{justify = 'center',
            ui.stack{width = 345, height = 345,
                ui.image{image = '@home-dial', anchor = 'stretch', anchorTo = 'parent', fit = 'contain', accessibilityHidden = true},
                ui.column{anchor = 'center', anchorTo = 'parent', alignItems = 'center', gap = 2,
                    Overview.display('target', 63),
                    Overview.label('Target temperature', 'caption', 'textMuted'),
                },
                ui.label{text = '10°', font = 'caption', color = 'textMuted', anchor = 'bottomLeft', anchorTo = 'parent', margin = {0, 0, 36, 5}},
                ui.label{text = '30°', font = 'caption', color = 'textMuted', anchor = 'bottomRight', anchorTo = 'parent', margin = {0, 5, 36, 0}},
            },
        },
        ui.row{gap = 10,
            adjust('Lower target temperature', 'minus', -0.5),
            ui.label{text = 'Setpoint', grow = 1, textAlign = 'center', font = 'body'},
            adjust('Raise target temperature', 'plus', 0.5),
        },
    }
end

local deviceTones = {
    lights = {panel = '#FFAA561D', tint = '#FFFFCF9A'},
    climate = {panel = '#FF146B9B', tint = '#FFB6EAFF'},
    blinds = {panel = '#FF16706C', tint = '#FFB0FFF0'},
    audio = {panel = '#FF694097', tint = '#FFE9C2FF'},
}

function Overview.tileStyle(id, on)
    return {colors = {panel = on and deviceTones[id].panel or colors.panel}, metrics = {panelRadius = 21}}
end

function Overview.toggleTile(id, text, symbol, accessible, on, action)
    return Overview.surface{
        id = 'tile-' .. id, minHeight = 190, padding = 13, gap = 6, style = Overview.tileStyle(id, on),
        ui.row{gap = 6, ui.label{id = 'state-' .. id, text = on and 'On' or 'Off', font = 'caption', grow = 1},
            ui.toggle{id = 'toggle-' .. id, checked = on, accessibilityLabel = accessible,
                style = {colors = {accent = deviceTones[id].tint}, metrics = {toggleWidth = 61, toggleHeight = 28, toggleKnobInset = 3}},
                onChange = function(event) action(event.checked) end}},
        ui.row{justify = 'center', grow = 1, Overview.icon(symbol, 50, colors.ink)},
        ui.label{text = text, font = 'body', textAlign = 'center', wrap = false, minScale = 0.78},
    }
end

function Overview:devices()
    local home = self.home
    return Overview.surface{
        style = Style.group, padding = 16, gap = 11,
        Overview.section('My devices', ui.button{icon = '@home-devices', variant = 'icon', accessibilityLabel = 'Open all devices', onClick = function() self.navigate('devices') end}),
        ui.grid{columns = 2, gap = 11, alignItems = 'stretch',
            Overview.toggleTile('lights', 'Lights', 'bulb', 'Toggle living room lights', home:room('living').on, function(on) home:setRoomPower(home:room('living'), on) end),
            Overview.toggleTile('climate', 'Climate', 'thermostat', 'Toggle climate', home.climate.mode ~= 'off', function() home:toggleClimate() end),
            Overview.toggleTile('blinds', 'Blinds', 'blinds', 'Toggle blinds', home.blinds > 0, function(open)
                home.blinds = open and 100 or 0
                home:customize()
            end),
            Overview.toggleTile('audio', 'Sound', 'speaker', 'Toggle speaker', home.speaker.playing, function(on)
                home.speaker.playing = on
                home:customize()
            end),
        },
    }
end

function Overview:build()
    return ui.scroll{fill = true, align = 'stretch',
        ui.row{gap = 17, lineGap = 17, wrap = true, alignItems = 'stretch', padding = {2, 0, 7, 0},
            ui.column{grow = 1.60, minWidth = 381, gap = 16, self:hero(), self:energy()},
            ui.column{grow = 1, minWidth = 328, gap = 15, self:weather(), self:sun(), self:sensors(), self:music()},
            ui.column{grow = 0.95, minWidth = 390, gap = 16, self:thermostat(),
                Overview.surface{style = Style.inset, padding = {14, 19}, gap = 9,
                    ui.row{gap = 12,
                        ui.column{grow = 1, gap = 2, ui.label{id = 'door-status', text = '', font = 'heading'}, Overview.label('Doors locked', 'caption', 'textMuted')},
                        ui.column{grow = 1, gap = 2, ui.label{id = 'washer', text = '', font = 'heading'}, Overview.label('Laundry', 'caption', 'textMuted')},
                    },
                }, self:devices()},
        },
    }
end

function Overview:show(id, value)
    if self.values[id] ~= value then
        self.values[id] = value
        self.gui:set(id, {text = value})
    end
end

function Overview:updateWeather()
    local home = self.home
    self:show('clock', Text.clock(home.minute * 60))
    self:show('outdoor', Text.format('%.0f°', home:outdoorTemperature(), 1))
    local day = math.floor(home.minute / Home.minutesPerDay)
    if self.weatherDay == day then
        return
    end
    self.weatherDay = day
    local now = home:weather(0)
    self.gui:set('weather-now', {image = '@home-' .. now.icon, color = 'accentText', style = {colors = {accentText = now.icon == 'sun' and colors.orange or '#FFFFFFFF'}}})
    self:show('condition', now.text)
    for index = 1, 3 do
        local forecast, weekday = home:weather(index)
        self.gui:set('weather-icon-' .. index, {image = '@home-' .. forecast.icon, color = 'accentText', style = {colors = {accentText = forecast.icon == 'sun' and colors.orange or '#FFFFFFFF'}}})
        self:show('weather-day-' .. index, index == 1 and 'Tomorrow' or weekday)
        self:show('weather-kind-' .. index, forecast.text)
        self:show('weather-range-' .. index, string.format('%d° / %d°', forecast.mean + forecast.swing, forecast.mean - forecast.swing))
    end
end

function Overview:updateEnergy()
    local home = self.home
    local day = math.floor(home.minute / Home.minutesPerDay)
    if self.energyDay ~= day or self.energySelected ~= self.day then
        self.energyDay, self.energySelected = day, self.day
        for index = 1, Home.daysShown do
            local name = index == Home.daysShown and 'Today' or home:usageDay(index)
            self.gui:set('day-' .. index, {text = name, accessibilityLabel = name .. ' energy', checked = self.day == index})
        end
        self:show('energy-caption', self.day == Home.daysShown and 'Today · so far' or home:usageDay(self.day) .. ' · daily total')
    end
    self:show('energy-total', Text.format('%.1f kWh', home.dailyEnergy[self.day], 0.1))
    local lighting, climate, laundry, sound = home:devicePower()
    self:showPower(loads[1], climate)
    self:showPower(loads[2], laundry)
    self:showPower(loads[3], lighting)
    self:showPower(loads[4], sound)
end

function Overview:showPower(load, kilowatts)
    self:show('power-' .. load.id, Text.format('%d W', kilowatts * 1000, 1))
    local step = math.floor(kilowatts / load.maximum * 120)
    if self.values[load.id] ~= step then
        self.values[load.id] = step
        self.gui:set('meter-' .. load.id, {value = step / 120})
    end
end

function Overview:showTile(id, on)
    self.gui:set('tile-' .. id, {style = Overview.tileStyle(id, on)})
    self.gui:set('toggle-' .. id, {checked = on})
    self:show('state-' .. id, on and 'On' or 'Off')
end

function Overview:update()
    local home, speaker = self.home, self.home.speaker
    self:updateWeather()
    self:updateEnergy()
    self:show('target', Text.format('%.1f°', home.climate.target, 0.1))
    self:show('indoor', Text.format('%.1f °C', home.climate.current, 0.1))
    self:show('indoor-pill', Text.format('Indoor %.1f °C', home.climate.current, 0.1))
    self:show('humidity', Text.format('%d%%', home.climate.humidity, 1))
    self:show('battery', Text.format('%d%%', home.battery * 100, 1))
    self:show('elapsed', Text.timestamp(speaker.cursor))
    self:show('washer', home.washer.running and Text.duration(math.ceil(home.washer.left) * 60) or (home.washer.left > 0 and 'Paused' or 'Ready'))
    local position = math.floor(speaker.cursor * 10) * 0.1
    if self.position ~= position then
        self.position = position
        self.gui:set('track-cursor', {value = position})
    end
    if self.revision ~= home.revision then
        self.revision = home.revision
        self:show('active-scene', home.scene and Home.scenes[home.scene].text or 'Custom scene')
        self:show('lighting', Text.number(home:lightsOn()))
        self:show('door-status', string.format('%d of %d', #home.locks - home:unlockedDoors(), #home.locks))
        self:show('mode', modeLabels[home.climate.mode])
        for _, mode in ipairs({'heat', 'cool', 'auto'}) do
            self.gui:set(mode, {checked = mode == home.climate.mode})
        end
        self:show('audio-state', speaker.playing and 'Playing' or 'Paused')
        self.gui:set('audio-toggle', {icon = speaker.playing and '@home-pause' or '@home-play', accessibilityLabel = speaker.playing and 'Pause Courtyard' or 'Play Courtyard'})
        self:showTile('lights', home:room('living').on)
        self:showTile('climate', home.climate.mode ~= 'off')
        self:showTile('blinds', home.blinds > 0)
        self:showTile('audio', speaker.playing)
    end
end

return Overview
