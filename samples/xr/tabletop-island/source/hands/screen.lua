-- The hands of a person at a flat screen: the mouse, the fingers and the ring that the keys, a gamepad or a remote move over the land. One press on the island acts with the tool of the bar, and a press beside it turns the table.
local haylen = require('haylen')
local input = require('haylen.input')
local m = require('haylen.math')
local system = require('haylen.system')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')

local Grip = require('hands.grip')
local Marker = require('view.marker')
local config = require('config')

local Screen = haylen.class('Screen')

-- How fast the ring of the keys goes over the land in meters per second, and how fast the right stick turns the table in points per second.
Screen.ringSpeed = 0.24
Screen.turnSpeed = 520

-- How far from the ring an animal may stand to be taken, in meters, and how many notches of a wheel a second of the zoom of the keys counts as.
Screen.takeReach = 0.06
Screen.zoomSpeed = 8

-- How long the ring of the keys shows after its last move, in seconds. On a television, which has no pointer, it always shows.
Screen.linger = system.info().deviceKind == 'tv' and math.huge or 6

function Screen.defineActions()
    input.defineAction({name = 'ring', type = 'vector', up = {'key:w', 'key:up', 'button:dpadUp'}, down = {'key:s', 'key:down', 'button:dpadDown'}, left = {'key:a', 'key:left', 'button:dpadLeft'}, right = {'key:d', 'key:right', 'button:dpadRight'}, bindings = {'stick:left'}})
    input.defineAction({name = 'act', type = 'button', bindings = {'key:space', 'key:enter', 'button:south'}})
    input.defineAction({name = 'lift', type = 'button', bindings = {'axis:rightTrigger+'}})
    input.defineAction({name = 'sink', type = 'button', bindings = {'axis:leftTrigger+'}})
    input.defineAction({name = 'turn', type = 'vector', bindings = {'stick:right'}})
    input.defineAction({name = 'take', type = 'button', bindings = {'key:f', 'button:north'}})
    input.defineAction({name = 'zoom', type = 'axis', positive = {'key:x', 'button:rightStick'}, negative = {'key:z', 'button:leftStick'}})
    input.defineAction({name = 'nextTool', type = 'button', bindings = {'key:e', 'button:rightShoulder', 'key:pause'}})
    input.defineAction({name = 'previousTool', type = 'button', bindings = {'key:q', 'button:leftShoulder'}})
end

-- The function `tool` answers the tool of the bar, and `on` hears what the hands do.
function Screen:init(world, island, things, cloud, camera, orbit, heightField, tool, on)
    self.island, self.things, self.camera, self.orbit, self.tool = island, things, camera, orbit, tool
    self.grip = Grip(island, cloud, on)
    self.marker = Marker(world, heightField)
    self.ring = m.vec3(0.05, 0, 0.12)
    self.taking = false
    self.shownFor = Screen.linger == math.huge and Screen.linger or 0
end

-- Whether the keys and the sticks belong to the island and not to the bar.
function Screen.holdsKeys()
    return ui.focusOwner() ~= 'control'
end

function Screen:aimAt(x, y)
    return {ray = self.camera:ray(x, y)}
end

function Screen:update(dt)
    local turn, zoom = m.vec2(0, 0), 0
    local fingers = self:fingers()
    if #fingers >= 2 then
        self.pointer = nil
        self.grip:release()
        turn, zoom = self:followPinch(fingers)
    elseif #fingers == 1 then
        self.spread = nil
        turn = self:follow(fingers[1].x, fingers[1].y, fingers[1].phase == 'began', fingers[1].phase ~= 'ended' and fingers[1].phase ~= 'cancelled', fingers[1], dt)
    else
        self.spread = nil
        turn, zoom = self:followMouse(dt)
    end
    if Screen.holdsKeys() and not self.pointer then
        turn = turn + self:followKeys(dt)
        zoom = zoom + input.value('zoom') * Screen.zoomSpeed * dt
    end
    self.orbit:update(dt, {rotate = turn, zoom = zoom})
    self:mark(fingers)
end

-- The fingers that belong to the island.
function Screen:fingers()
    local fingers = {}
    for _, touch in ipairs(input.touches()) do
        if not ui.usingPointer(touch.id) then
            fingers[#fingers + 1] = touch
        end
    end
    return fingers
end

-- Two fingers turn the table and come nearer or go away.
function Screen:followPinch(fingers)
    local first, second = fingers[1], fingers[2]
    local spread = math.sqrt((first.x - second.x) ^ 2 + (first.y - second.y) ^ 2)
    local zoom = 0
    if self.spread and self.spread > 8 and spread > 8 then
        zoom = math.log(spread / self.spread) * 9
    end
    self.spread = spread
    return m.vec2((first.deltaX + second.deltaX) / 2, (first.deltaY + second.deltaY) / 2), zoom
end

function Screen:followMouse(dt)
    local x, y = input.mousePosition()
    local dx, dy = input.mouseDelta()
    local _, scroll = input.mouseScroll()
    local isOver = ui.usingPointer()
    local turn = self:follow(x, y, input.mousePressed('left') and not isOver, input.mouseDown('left'), {deltaX = dx, deltaY = dy}, dt)
    if input.mouseDown('right') or input.mouseDown('middle') then
        turn = m.vec2(dx, dy)
    end
    if not input.mouseDown('left') and input.mouseReported() and not isOver then
        self.hover = self.things:alongRay(self.camera:ray(x, y))
    else
        self.hover = nil
    end
    return turn, isOver and 0 or scroll
end

-- Follows a press from where it lands: on a thing it acts, and anywhere else it turns the table. It answers the turn of this frame.
function Screen:follow(x, y, began, isDown, moved, dt)
    if began then
        local aim = self:aimAt(x, y)
        local thing = self.things:alongRay(aim.ray)
        self.pointer = thing and 'grip' or 'turn'
        self.shownFor = 0
        if thing then
            self.grip:grab(thing, self.tool(), aim)
        end
    end
    if self.pointer and not isDown then
        self.pointer = nil
        self.grip:release()
    elseif self.pointer == 'grip' then
        self.grip:move(self:aimAt(x, y), dt)
    elseif self.pointer == 'turn' then
        return m.vec2(moved.deltaX, moved.deltaY)
    end
    return m.vec2(0, 0)
end

-- The ring that the keys, the left stick or a remote move, which acts under itself or carries the animal that it took, and the right stick, which turns the table.
function Screen:followKeys(dt)
    local x, y = input.vector('ring')
    if x ~= 0 or y ~= 0 then
        self:moveRing(x, y, dt)
        self.shownFor = Screen.linger
    end
    self.shownFor = math.max(0, self.shownFor - dt)

    local taken = self:followTake(dt)
    local tool = not taken and self:keyToolDown() or nil
    if tool then
        self.shownFor = Screen.linger
        local aim = {point = self:ringPoint()}
        if tool == 'time' then
            self.island.clock:set(self.island.clock.hour + 3 * dt)
            self.grip.on('time', aim.point)
        elseif self.keyTool ~= tool then
            self.grip:grab({kind = 'land', point = aim.point}, tool, aim)
        else
            self.grip:move(aim, dt)
        end
    elseif self.keyTool then
        self.grip:release()
    end
    self.keyTool = tool

    local turnX, turnY = input.vector('turn')
    return m.vec2(turnX, turnY) * (Screen.turnSpeed * dt)
end

-- The tool that the keys and the buttons hold down, or nil.
function Screen:keyToolDown()
    if input.down('act') then
        return self.tool()
    end
    return input.down('lift') and 'raise' or input.down('sink') and 'lower' or nil
end

-- Where the ring lies on the land or on the sea.
function Screen:ringPoint()
    return m.vec3(self.ring.x, math.max(0, self.island.land:heightAt(self.ring.x, self.ring.z)), self.ring.z)
end

-- Takes the animal nearest to the ring as the button goes down, carries it with the ring and lets it go with the button. It answers whether the ring carries one.
function Screen:followTake(dt)
    if input.pressed('take') and not self.grip.kind then
        local thing = self.things:residentNear(self.ring, Screen.takeReach)
        if thing then
            self.taking = true
            self.grip:grab(thing, nil, {point = self:ringPoint() + m.vec3(0, Grip.hanging, 0)})
        end
    end
    if self.taking and not input.down('take') then
        self.taking = false
        self.grip:release()
    elseif self.taking then
        self.shownFor = Screen.linger
        self.grip:move({point = self:ringPoint() + m.vec3(0, Grip.hanging, 0)}, dt)
    end
    return self.taking
end

-- Moves the ring as the person sees the table, up the screen away from them, and keeps it on the block.
function Screen:moveRing(x, y, dt)
    local right = self.camera.rotation:rotate(m.right())
    local flat = m.vec3(right.x, 0, right.z):normalized()
    local ahead = m.vec3(flat.z, 0, -flat.x)
    self.ring = self.ring + (flat * x - ahead * y) * (Screen.ringSpeed * dt)
    local away = math.sqrt(self.ring.x ^ 2 + self.ring.z ^ 2)
    local most = config.land.radius - 0.03
    if away > most then
        self.ring = self.ring * (most / away)
    end
end

-- Shows the ring where the hand acts or would act, and the seed that it carries.
function Screen:mark(fingers)
    local grip = self.grip
    local at, tool
    if grip.kind == 'bowl' then
        at, tool = grip.over, 'plant'
    elseif grip.kind and Marker.colors[grip.kind] and grip.kind ~= 'time' then
        at, tool = grip.at, grip.kind
    elseif not grip.kind and #fingers == 0 and self.hover and self.hover.kind == 'land' and self.shownFor == 0 then
        at, tool = self.hover.point, self.tool()
    elseif self.shownFor > 0 then
        at, tool = self.ring, self.tool()
    end
    self.marker:showRing(at, tool, tool == 'plant' and 0.016 or Grip.radius * 0.86)
    self.marker:showSeed(grip.kind == 'bowl' and grip.at or nil)
end

-- Lets go of everything, such as when a session of XR takes the island.
function Screen:rest()
    self.pointer, self.keyTool, self.hover = nil, nil, nil
    self.taking = false
    self.grip:release()
    self.marker:hide()
end

-- Fits the lens to the window: the block fills a wide view by its height and a tall one by its width.
function Screen:fit()
    local visible = viewport.visibleRect()
    local isTall = visible.height > visible.width * 1.05
    self.camera.fovAxis = isTall and 'horizontal' or 'vertical'
    self.camera.fieldOfView = math.rad(isTall and 39 or 36)
end

return Screen
