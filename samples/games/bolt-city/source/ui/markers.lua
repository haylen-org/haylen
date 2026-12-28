-- The marks over the picture: the goal of the task with its distance, which stays at the edge while it is out of the view, the moods of the robots, of which a chase stays at the edge too, and the crosshair with the charge of the launcher.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local m = require('haylen.math')
local viewport = require('haylen.viewport')

local Markers = {}

Markers.radius = 34
Markers.margin = 90

-- The distance in meters under which the goal needs no mark, and how high over it the mark floats.
Markers.near = 7
Markers.rise = m.vec3(0, 3.2, 0)

-- The distance within which a robot shows its mood.
Markers.moodReach = 45

-- The place of a mark in the safe area for the point of the world, on its edge when the point lies outside of the view or behind the eye, with the angle toward it then.
function Markers.place(camera, point, area)
    local x, y, depth = camera:project(point)
    local middleX, middleY = area.x + area.width / 2, area.y + area.height / 2
    local dx, dy = x - middleX, y - middleY
    if depth <= 0 then
        dx, dy = -dx, math.abs(dy)
    end
    local halfX, halfY = area.width / 2 - Markers.margin, area.height / 2 - Markers.margin
    local over = math.max(math.abs(dx) / halfX, math.abs(dy) / halfY)
    local angle = nil
    if depth <= 0 or over > 1 then
        dx, dy = dx / over, dy / over
        angle = math.atan(dy, dx)
    end
    return middleX + dx, middleY + dy, angle
end

-- A tip on the rim of a mark at the edge of the picture, which points out of it toward what the mark names.
function Markers.drawTip(x, y, angle, color)
    local out = m.vec2(math.cos(angle), math.sin(angle))
    local side = m.vec2(-out.y, out.x)
    local middle = m.vec2(x, y)
    local base, tip = middle + out * (Markers.radius + 5), middle + out * (Markers.radius + 23)
    graphics2d.drawPolygon({base + side * 15, tip, base - side * 15}, color)
end

function Markers.draw(city)
    graphics2d.beginScreen()
    if city.faint or city.triumph then
        return
    end
    local area = viewport.safeRect()
    local goal, icon = city.missions:goal()
    local distance = goal and goal:distance(city.player.position)
    if goal and distance > Markers.near then
        local x, y, angle = Markers.place(city.view.camera, goal + Markers.rise, area)
        Markers.drawGoal(x, y, angle, distance, icon)
    end
    for _, robot in ipairs(city.robots.robots) do
        if robot.alive then
            Markers.drawMood(city, robot, area)
        end
    end
    if city.player:canShoot() then
        Markers.drawCrosshair(city.arsenal:current(), city.view.crosshair)
    elseif city.repair > 0.01 then
        Markers.drawRing(area.x + area.width / 2, area.y + area.height / 2, 54, city.repair, '#FFFFD76A')
    end
end

function Markers.text(text, x, y, size, color)
    graphics2d.drawText(assets.font('fonts/lilita-one-regular.ttf'), text, x, y, {size = size, color = color, outlineWidth = 3, outlineColor = '#FF1E1B33', anchor = {0.5, 0}})
end

function Markers.drawGoal(x, y, angle, distance, icon)
    local radius = Markers.radius
    if angle then
        Markers.drawTip(x, y, angle, '#FFFFC62E')
    end
    graphics2d.drawShape({x - radius, y - radius, radius * 2, radius * 2}, {kind = 'ellipse', color = '#D92F3352', borderWidth = 4, borderColor = '#FFFFC62E'})
    graphics2d.drawVector(assets.vectorImage('ui/icons/' .. icon .. '.svg'), x, y, {width = 40, height = 40})

    -- The distance stands under the mark, and over it where the tip points down.
    local down = angle and math.sin(angle) > 0.5
    Markers.text(string.format('%d m', math.floor(distance + 0.5)), x, down and y - radius - 34 or y + radius + 6, 24, '#FFFFFFFF')
end

-- A sign over a robot: that it saw the mechanic, which stays at the edge while the robot is out of the view, or that it looks for something.
function Markers.drawMood(city, robot, area)
    local sign = robot.mood == 'chase' and '!' or robot.mood == 'search' and '?' or nil
    if not sign or robot.position:distance(city.player.position) > Markers.moodReach then
        return
    end
    local top = robot.position + m.vec3(0, robot.lift + robot.values.height + 0.9, 0)
    if sign == '!' then
        local x, y = Markers.place(city.view.camera, top, area)
        Markers.text(sign, x, y - 30, 54, '#FFFF5A48')
        return
    end
    local x, y, depth = city.view.camera:project(top)
    if depth > 0 then
        Markers.text(sign, x, y - 30, 54, '#FFFFD76A')
    end
end

function Markers.drawRing(x, y, radius, share, color)
    graphics2d.drawRing(x, y, radius, 10, '#A01E1B33')
    graphics2d.drawArc(x, y, radius, 6, -math.pi / 2, -math.pi / 2 + share * math.pi * 2, color)
end

function Markers.drawCrosshair(weapon, place)
    local x, y = place.x, place.y
    graphics2d.drawCircle(x, y, 6, '#C01E1B33')
    graphics2d.drawCircle(x, y, 3.5, '#FFFFFFFF')
    local charge = weapon:charge()
    if charge > 0.25 then
        Markers.drawRing(x, y, 26, charge, weapon:isCharged() and '#FF5BE7D8' or '#FFFFFFFF')
    end
end

return Markers
