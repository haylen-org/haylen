-- The parts that every page is made of, so a card, a row, a tile and a control look and answer the same everywhere: one padding, one title, one way to tell on from off.
local ui = require('haylen.ui')

local Home = require('home')
local LoadBar = require('kinds.load-bar')
local Style = require('style')
local Week = require('kinds.week')

local Parts = {}

local space = Style.space

function Parts.image(name)
    return 'icons/' .. name .. '.svg'
end

function Parts.icon(name, size, color, id)
    return ui.icon{id = id, image = Parts.image(name), size = size or 28, color = color or 'text'}
end

function Parts.caption(text, id)
    return ui.label{id = id, text = text or '', font = 'caption', color = 'textMuted'}
end

-- A number that stands out of its card, on one line in the size of the scale.
function Parts.figure(id, size, text)
    return ui.label{id = id, text = text or '', font = 'title', wrap = false, minScale = 0.7, style = Style.text('title', size or 'figure')}
end

-- An icon on a round ground in the color of its tone, which the title of a card and the start of a row show.
function Parts.disc(name, tone, id)
    local colors = Style.tones[tone or 'neutral']
    return ui.stack{id = id, width = 48, height = 48, accessibilityHidden = true, style = Parts.discStyle(tone),
        ui.icon{id = id and id .. '-icon', image = Parts.image(name), size = 26, color = colors.ink, align = 'center'},
    }
end

function Parts.discStyle(tone)
    return {background = Style.tones[tone or 'neutral'].ground, radius = Style.radius.full}
end

-- Gives a disc another icon and another tone, such as a lock that opened.
function Parts.setDisc(gui, id, name, tone)
    gui:set(id, {style = Parts.discStyle(tone)})
    gui:set(id .. '-icon', {image = Parts.image(name), color = Style.tones[tone].ink})
end

function Parts.card(properties)
    properties.padding = properties.padding or space.xl
    properties.gap = properties.gap or space.l
    properties.alignItems = properties.alignItems or 'stretch'
    return ui.panel(properties)
end

-- The title of a card with what stands at its end, such as a button or a reading.
function Parts.title(text, trail)
    return ui.row{gap = space.m, minHeight = 48, ui.label{text = text, font = 'heading', grow = 1}, trail}
end

function Parts.link(label, action)
    return ui.button{icon = Parts.image('chevron'), variant = 'icon', width = 48, height = 48, style = {margin = {['end'] = -14}}, accessibilityLabel = label, onClick = action}
end

-- A row of a list: a disc, a name with its state under it and a control at the end.
function Parts.row(options)
    return ui.row{gap = space.l, minHeight = 64,
        Parts.disc(options.icon, options.tone, options.id and options.id .. '-disc'),
        ui.column{gap = 2, grow = 1, ui.label{text = options.text}, options.id and Parts.caption('', options.id .. '-state') or Parts.caption(options.detail)},
        options.trail,
    }
end

function Parts.segments(options)
    options.style = Style.segments
    options.align = 'stretch'
    return ui.segmentedControl(options)
end

-- A tile that turns a thing on and off with its whole face: raised while it is off and lit while it is on. The button takes the press and the focus, and the icon and the words lie over it.
function Parts.tile(options)
    return ui.stack{grow = options.grow, minWidth = options.minWidth, height = options.height or 116,
        ui.button{id = options.id, align = 'stretch', class = 'tile', accessibilityLabel = options.label, accessibilityRole = options.role or 'switch', onClick = options.onClick},
        ui.column{align = 'stretch', padding = options.padding or {14, space.l}, gap = 0, pointer = 'none', accessibilityHidden = true, alignItems = options.center and 'center' or 'start',
            Parts.icon(options.icon, options.iconSize or 32, 'text', options.id .. '-icon'),
            ui.spacer{grow = 1},
            ui.label{id = options.id .. '-text', text = options.text, font = 'button', wrap = false, minScale = 0.75},
            options.state and ui.label{id = options.id .. '-state', text = '', font = 'caption', color = 'textMuted', wrap = false, minScale = 0.8} or nil,
        },
    }
end

function Parts.setTile(gui, id, on, state)
    local ink = on and 'onAccent' or 'text'
    gui:set(id, {checked = on})
    gui:set(id .. '-icon', {color = ink})
    gui:set(id .. '-text', {color = ink})
    if state then
        gui:set(id .. '-state', {text = state, color = on and 'onAccent' or 'textMuted'})
    end
end

-- The dial of the climate with the target in its middle and the two buttons that move it in its opening, over the modes.
function Parts.thermostat(home, size)
    local function step(label, icon, amount)
        return ui.button{icon = Parts.image(icon), width = 64, height = 64, style = {radius = Style.radius.full}, accessibilityLabel = label, onClick = function() home:adjustTemperature(amount) end}
    end
    return ui.column{gap = space.l, alignItems = 'center',
        ui.stack{width = size, height = size,
            ui.climateDial{id = 'dial', align = 'stretch', target = home.climate.target, current = home.climate.current, mode = home.climate.mode, accessibilityHidden = true},
            ui.column{align = 'center', gap = 0, alignItems = 'center', margin = {0, 0, 20, 0},
                Parts.caption('', 'climate-mode'),
                ui.row{gap = 2, alignItems = 'start', Parts.figure('target', 'display'), ui.label{text = '°', font = 'title', style = Style.text('title', 'figure'), margin = {top = 10}}},
                Parts.caption('', 'indoor'),
            },
            ui.row{gap = space.xl, anchor = 'bottom', anchorTo = 'parent',
                step('Lower target temperature', 'minus', -0.5),
                step('Raise target temperature', 'plus', 0.5),
            },
        },
        Parts.segments{id = 'mode', accessibilityLabel = 'Climate mode', selected = home.climate.mode,
            items = {{id = 'heat', text = 'Heat'}, {id = 'cool', text = 'Cool'}, {id = 'auto', text = 'Auto'}, {id = 'off', text = 'Off'}},
            onChange = function(event) home:setClimateMode(event.selected) end},
    }
end

-- The energy of the chosen day with how it compares, over the bars of the week. A clear button over each bar takes the press and the focus, so a finger, a mouse and a remote choose a day alike. The bars take the height that the card leaves.
function Parts.week(height, onSelect)
    local days = {}
    for index = 1, Home.daysShown do
        days[index] = ui.button{id = 'day-' .. index, variant = 'toolbar', grow = 1, align = 'stretch', accessibilityRole = 'radioButton',
            style = {metrics = {controlHeight = 32, controlPaddingX = 0}, radius = 12, checked = {background = '#00FFFFFF'}, hovered = {background = '#0FFFFFFF'}},
            onClick = function() onSelect(index) end}
    end
    return ui.column{grow = 1, gap = Style.space.l,
        ui.row{gap = Style.space.m, alignItems = 'baseline', Parts.figure('energy-total'), Parts.caption('', 'energy-day'), ui.spacer{grow = 1}},
        ui.label{id = 'energy-difference', text = '', font = 'caption', color = 'successText'},
        ui.stack{grow = 1, minHeight = height,
            ui.energyWeek{id = 'week', align = 'stretch', accessibilityLabel = 'Energy use of the week'},
            ui.row{gap = 0, align = 'stretch', margin = {start = Week.scaleWidth}, children = days},
        },
    }
end

-- What the home uses now as one bar with its legend.
function Parts.loads()
    local legend = {}
    for index, part in ipairs(LoadBar.parts) do
        legend[index] = ui.row{gap = Style.space.s, minHeight = 28,
            ui.panel{width = 12, height = 12, padding = 0, style = {background = part.color, radius = 4}, accessibilityHidden = true},
            ui.label{text = part.text, font = 'caption', color = 'textMuted', grow = 1, accessibilityHidden = true},
            ui.label{id = 'load-' .. part.id, text = '', font = 'caption'},
        }
    end
    return ui.column{gap = Style.space.m,
        ui.row{gap = Style.space.m, Parts.caption('Using now'), ui.spacer{grow = 1}, ui.label{id = 'load-total', text = '', font = 'button'}},
        ui.loadBar{id = 'loads', height = 16, accessibilityHidden = true},
        ui.grid{columns = 2, gap = Style.space.xl, rowGap = Style.space.xs, children = legend},
    }
end

return Parts
