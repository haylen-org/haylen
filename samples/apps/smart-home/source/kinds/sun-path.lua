-- The way of the sun over the day, `ui.sunPath`: an arc from sunrise to sunset over the horizon, lit up to where the sun stands.
local ui = require('haylen.ui')

local Drawing = require('drawing')
local Style = require('style')

local SunPath = {steps = 48}

-- A point of the arc for a share of the daylight from 0 at sunrise to 1 at sunset.
function SunPath.point(share, bounds)
    return 18 + (bounds.width - 36) * share, bounds.height - 6 - (bounds.height - 30) * math.sin(share * math.pi)
end

function SunPath.line(bounds, from, to)
    local points = {}
    for step = 0, SunPath.steps do
        local x, y = SunPath.point(from + (to - from) * step / SunPath.steps, bounds)
        points[#points + 1], points[#points + 2] = x, y
    end
    return points
end

function SunPath.paint(path, bounds, list)
    local share = math.max(0, math.min(1, path.share))
    Drawing.add(list, {draw = 'line', points = SunPath.line(bounds, 0, 1), width = 4, color = Style.color.groove})
    if share > 0 then
        Drawing.add(list, {draw = 'line', points = SunPath.line(bounds, 0, share), width = 4, color = Style.color.amber})
    end
    Drawing.rule(list, 0, bounds.height - 6, bounds.width, Drawing.pixel(), Style.color.groove)

    local x, y = SunPath.point(share, bounds)
    local up = share > 0 and share < 1
    if up then
        Drawing.disc(list, x, y, 20, '#40FFB84D', 14)
    end
    Drawing.disc(list, x, y, 11, up and Style.color.amber or Style.color.muted)
end

function SunPath.register()
    ui.addComponent('sunPath', {properties = {share = 0}, paint = SunPath.paint})
end

return SunPath
