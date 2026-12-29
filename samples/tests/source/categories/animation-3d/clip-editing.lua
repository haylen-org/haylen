-- Clip editing: a paper plane flies a figure eight from a clip baked in Lua at 60 keys a second, in the left pane as it is and in the right pane through the edit that the person picks: a trim of the part between two times, the clip joined with a loop in the air, a resample at fewer frames a second, an optimization or a compression within a tolerance, or the clip made additive against its own pose at a time, which a pose adds by a weight over that pose, with a line from the reference pose to the plane that shows the difference it adds. Beads mark the keys of each position track and dots trace its curve, so fewer keys and corners show at once, and the status compares the keys, the memory and the largest gap from the original.
local animation3d = require('haylen.animation3d')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')

local ClipEditing = haylen.class('ClipEditing3D', Stage3D)

ClipEditing.panes = 2
ClipEditing.yaw = math.rad(-15)
ClipEditing.pitch = math.rad(40)

ClipEditing.edits = {{id = 'optimize', text = 'Optimize'}, {id = 'compress', text = 'Compress'}, {id = 'resample', text = 'Resample'}, {id = 'trim', text = 'Trim'}, {id = 'join', text = 'Join a loop'}, {id = 'additive', text = 'Additive'}}

-- The rate the flight is baked at, how long the figure eight and the loop last, the height the plane flies at and how many dots trace a curve.
ClipEditing.bakeRate = 60
ClipEditing.flightTime = 4
ClipEditing.loopTime = 2
ClipEditing.height = 1.3
ClipEditing.curveDots = 120

-- How long the plane glows after a chime event.
ClipEditing.glowTime = 0.3

function ClipEditing:enter()
    self.edit = 'optimize'
    self.tolerance = 2
    self.rate = 8
    self.trimStart, self.trimEnd = 1, 3
    self.referenceTime = 0
    self.weight = 1
    self.results = Results(self.entry.code)
    self.original = ClipEditing.bake('flight', ClipEditing.flightTime, ClipEditing.figureEight, {bank = 2.5, events = {{time = 1, name = 'chime'}, {time = 3, name = 'chime'}}})
    self.originalText = ClipEditing.describe(self.original)
    local start = ClipEditing.figureEight(ClipEditing.flightTime)
    local heading = (ClipEditing.figureEight(ClipEditing.flightTime) - ClipEditing.figureEight(ClipEditing.flightTime - 0.01)):normalized()
    self.loop = ClipEditing.bake('loop', ClipEditing.loopTime, function(time) return ClipEditing.loopInTheAir(start, heading, time) end, {bank = 0})

    local paper = graphics3d.newMesh({positions = {m.vec3(0, 0, -0.45), m.vec3(-0.32, 0, 0.25), m.vec3(0, 0, 0.25), m.vec3(0.32, 0, 0.25), m.vec3(0, -0.1, 0.25)}, indices = {1, 2, 3, 1, 3, 4, 1, 3, 5}, generateNormals = math.rad(10)})
    -- The plane is blue on the plinth and turns yellow while it glows after a chime.
    local plane = self:material('body', {doubleSided = true})
    self.planeMaterials = {{plane}, {self:material('accent', {doubleSided = true})}}
    local bead = graphics3d.newMaterial({model = 'unlit', baseColor = parts.colors.coral})
    local dot = graphics3d.newMaterial({model = 'unlit', baseColor = parts.colors.cream})
    local sphere = shapes.sphere(1)
    self.sphere, self.beadMaterial = sphere, bead
    -- A pose of one bone named after the target of the tracks, which the additive clip moves over the reference pose of the flight.
    self.pose = animation3d.newPose(animation3d.newSkeleton({{name = 'Plane'}}))
    self.views = {}
    for pane = 1, 2 do
        local world = self:renderWorld(pane)
        local view = {world = world, plane = world:add({mesh = paper, materials = self.planeMaterials[1]}), beads = {}, dots = {}, glow = 0, glowing = false}
        for index = 1, ClipEditing.curveDots do
            view.dots[index] = world:add({mesh = sphere, materials = {dot}, castsShadows = false})
        end
        view.reference = world:add({mesh = sphere, materials = {parts.material('sun')}, castsShadows = false, visible = false})
        view.player = animation3d.newClipPlayer(self.original)
        view.player:on('event', function() view.glow = ClipEditing.glowTime end, {owner = self})
        self.views[pane] = view
    end
    self:look({bounds = m.box3d({-2.6, 0, -1.8}, {2.6, 2.6, 1.8})})
    self:ground()
    self:title(1, 'Original, baked at 60 keys a second')
    self:applyEdit()
    self.referenceLabel = self:label({at = m.vec3(0, 0, 0), text = 'Reference pose', pane = 2, side = 'left'})
    self.differenceLabel = self:label({at = m.vec3(0, 0, 0), text = string.format('[color=%s]Added difference[/color]', Test.warm), pane = 2})

    self:frame({
        hint = 'The left plane flies the clip as it was baked, the right one the edit you pick. The coral beads mark the keys of the position track: an optimization keeps the keys that a straight line cannot bring back, and a resample keeps a fixed rate, whose corners show at a few frames a second. The additive clip holds only the difference from the pose at its reference time, the yellow ball, and the line shows what it adds over that pose: at full weight the plane flies the whole figure eight, and a lower weight flies a smaller one around the ball.',
        code = self:source(),
        controls = {
            ui.formField{label = 'Edit', ui.stepper{id = 'edit', items = ClipEditing.edits, selected = self.edit, loop = true, onChange = function(event) self:setValue('edit', event.selected) end}},
            ui.formField{label = 'Tolerance of an optimization or a compression, in centimeters', ui.slider{id = 'tolerance', min = 0, max = 20, step = 0.5, value = self.tolerance, showValue = true, decimals = 1, onChange = function(event) self:setValue('tolerance', event.value) end}},
            ui.formField{label = 'Frames a second of a resample', ui.slider{id = 'rate', min = 1, max = 30, step = 1, value = self.rate, showValue = true, decimals = 0, onChange = function(event) self:setValue('rate', event.value) end}},
            ui.formField{label = 'Part that a trim keeps, in seconds', ui.rangeSlider{id = 'trim', min = 0, max = ClipEditing.flightTime, step = 0.25, low = self.trimStart, high = self.trimEnd, showValue = true, onChange = function(event) self:setTrim(event.low, event.high) end}},
            ui.formField{label = 'Time of the reference pose of the additive clip', ui.slider{id = 'reference', min = 0, max = ClipEditing.flightTime, step = 0.25, value = self.referenceTime, showValue = true, onChange = function(event) self:setValue('referenceTime', event.value) end}},
            ui.formField{label = 'Weight of the additive clip over its reference pose', ui.slider{id = 'weight', min = 0, max = 1, step = 0.05, value = self.weight, showValue = true, decimals = 2, onChange = function(event) self:setValue('weight', event.value) end}},
        },
    })
end

-- The figure eight at a time of the flight, in meters.
function ClipEditing.figureEight(time)
    local angle = 2 * math.pi * time / ClipEditing.flightTime
    return m.vec3(2.2 * math.sin(angle), ClipEditing.height + 0.35 * math.sin(3 * angle), 1.3 * math.sin(2 * angle))
end

-- A loop in the air that starts where the flight ends, along its heading, and comes back to that point.
function ClipEditing.loopInTheAir(start, heading, time)
    local angle = 2 * math.pi * time / ClipEditing.loopTime
    local radius = 0.9
    local level = m.vec3(heading.x, 0, heading.z):normalized()
    return start + level * (radius * math.sin(angle)) + m.vec3(0, radius * (1 - math.cos(angle)), 0)
end

-- Bakes a path into a clip of position and rotation keys at the bake rate. The plane points along its path and turns its top toward the inside of each curve, leaning toward the sky by the option `bank`, so it banks into the turns of the figure eight and flies the loop upside down at its top.
function ClipEditing.bake(name, duration, path, options)
    local count = duration * ClipEditing.bakeRate
    local step = 1 / ClipEditing.bakeRate
    local times, positions, rotations = {}, {}, {}
    local last = nil
    for key = 0, count do
        local time = key * step
        local at = path(time)
        local before, after = path(time - step), path(time + step)
        local velocity = (after - before) / (2 * step)
        local bend = (after - at * 2 + before) / (step * step)
        local center = (bend:length() > 1.0e-3 and bend:normalized() or m.vec3(0, 1, 0))
        local up = (m.vec3(0, options.bank, 0) + center):normalized()
        local turn = m.lookRotation(velocity:normalized(), up)
        if last and last:dot(turn) < 0 then
            turn = m.quat(-turn.x, -turn.y, -turn.z, -turn.w)
        end
        last = turn
        times[#times + 1] = time
        positions[#positions + 1], positions[#positions + 2], positions[#positions + 3] = at.x, at.y, at.z
        rotations[#rotations + 1], rotations[#rotations + 2], rotations[#rotations + 3], rotations[#rotations + 4] = turn.x, turn.y, turn.z, turn.w
    end
    return animation3d.newClip({
        name = name,
        tracks = {
            animation3d.newTrack({target = 'Plane', property = 'position', type = 'vec3', times = times, values = positions}),
            animation3d.newTrack({target = 'Plane', property = 'rotation', type = 'quat', times = times, values = rotations}),
        },
        events = options.events,
    })
end

-- The clip of the edit with the values of the controls.
function ClipEditing:edited()
    local clip = self.original
    if self.edit == 'optimize' then
        return clip:optimized(self.tolerance / 100)
    elseif self.edit == 'compress' then
        return clip:compressed(self.tolerance / 100)
    elseif self.edit == 'resample' then
        return clip:resampled(self.rate)
    elseif self.edit == 'trim' then
        return clip:trimmed(self.trimStart, self.trimEnd)
    elseif self.edit == 'join' then
        return clip:joined(self.loop)
    end
    return clip:toAdditive(clip, {time = self.referenceTime})
end

function ClipEditing:setValue(key, value)
    self[key] = value
    self:applyEdit()
end

-- A trim keeps at least a quarter of a second inside the flight.
function ClipEditing:setTrim(low, high)
    local finish = math.max(high, math.min(low + 0.25, ClipEditing.flightTime))
    self.trimStart, self.trimEnd = math.min(low, finish - 0.25), finish
    self:applyEdit()
end

-- Plays the edit in the right pane from where the left one stands, and shows the keys and the curves of both.
function ClipEditing:applyEdit()
    local edited = self:edited()
    local right = self.views[2]
    right.player.clip = edited
    self:title(2, string.format('Edited: %s', ClipEditing.editText(self.edit)))
    right.player.time = math.min(self.views[1].player.time, edited.duration)
    right.reference.visible = self.edit == 'additive'
    right.reference.transform = m.compose(self.original:track('Plane', 'position'):sample(self.referenceTime), nil, {0.08, 0.08, 0.08})
    self:placeKeys(self.views[1], self.original, false)
    self:placeKeys(right, edited, self.edit == 'additive')
    self.gap = self:largestGap(edited)
    self.editedText = ClipEditing.describe(edited)
    self:setCode(self:source())
    self:checkFirstEdit(edited)
end

-- The first edit, an optimization within 2 centimeters, keeps far fewer keys and stays within its tolerance.
function ClipEditing:checkFirstEdit(edited)
    if self.checked then
        return
    end
    self.checked = true
    local before, after = self.original.tracks[1].keyCount, edited.tracks[1].keyCount
    local kept = after < before / 2 and self.gap <= self.tolerance / 100 + 1.0e-3
    self.results:set('optimize', kept and 'pass' or 'fail', 'An optimized clip keeps fewer keys within its tolerance', string.format('The position track went from %d keys to %d, and each key of the original is at most %.2f cm away on any axis, within a tolerance of %.1f cm.', before, after, self.gap * 100, self.tolerance))
    self:checkAdditive()
end

-- The flight made additive against its pose at a second and added at full weight over that pose flies the flight again, so the plane stays on its figure eight in the air.
function ClipEditing:checkAdditive()
    local additive = self.original:toAdditive(self.original, {time = 1})
    local track = self.original:track('Plane', 'position')
    local largest = 0
    for step = 0, 16 do
        local time = step / 16 * ClipEditing.flightTime
        self.pose:sample(self.original, 1)
        self.pose:sampleAdditive(additive, time, {weight = 1})
        largest = math.max(largest, (self.pose:transform('Plane').position - track:sample(time)):length())
    end
    self.results:set('additive', largest < 1.0e-3 and 'pass' or 'fail', 'An additive clip added at full weight over its reference pose flies the flight again', string.format('The plane strays at most %.2f mm from the flight.', largest * 1000))
end

-- How far the edit strays from each key of the original on any axis, which is what the tolerance of an optimization bounds. An additive clip, a trim or a joined loop runs on other times, so it has no such gap.
function ClipEditing:largestGap(edited)
    if self.edit == 'additive' or self.edit == 'trim' or self.edit == 'join' then
        return nil
    end
    local original, changed = self.original:track('Plane', 'position'), edited:track('Plane', 'position')
    local times = original:times()
    local largest = 0
    for key = 1, #times do
        local before, after = original:sample(times[key]), changed:sample(times[key])
        largest = math.max(largest, math.abs(before.x - after.x), math.abs(before.y - after.y), math.abs(before.z - after.z))
    end
    return largest
end

-- Where the plane of a clip stands at a time: the value of its position track, or for an additive clip its difference added by the weight over the reference pose of the flight.
function ClipEditing:positionOf(clip, time, additive)
    if not additive then
        return clip:track('Plane', 'position'):sample(time)
    end
    return self:addedOver(clip, time).position
end

-- The transform of the plane with the additive clip at a time added by the weight over the pose of the flight at the reference time.
function ClipEditing:addedOver(clip, time)
    self.pose:sample(self.original, self.referenceTime)
    self.pose:sampleAdditive(clip, time, {weight = self.weight})
    return self.pose:transform('Plane')
end

-- A bead on every key of the position track of a clip and dots along its curve.
function ClipEditing:placeKeys(view, clip, additive)
    local track = clip:track('Plane', 'position')
    local times = track:times()
    for index = 1, math.max(#times, #view.beads) do
        local bead = view.beads[index]
        if not bead then
            bead = view.world:add({mesh = self.sphere, materials = {self.beadMaterial}, castsShadows = false})
            view.beads[index] = bead
        end
        bead.visible = index <= #times
        if index <= #times then
            bead.transform = m.compose(self:positionOf(clip, times[index], additive), nil, {0.035, 0.035, 0.035})
        end
    end
    for index, dot in ipairs(view.dots) do
        dot.transform = m.compose(self:positionOf(clip, (index - 1) / (#view.dots - 1) * clip.duration, additive), nil, {0.015, 0.015, 0.015})
    end
end

-- The calls of the edit with the values of the controls.
function ClipEditing:source()
    local calls = {
        optimize = string.format('flight:optimized(%.3f)', self.tolerance / 100),
        compress = string.format('flight:compressed(%.3f)', self.tolerance / 100),
        resample = string.format('flight:resampled(%d)', self.rate),
        trim = string.format('flight:trimmed(%.2f, %.2f)', self.trimStart, self.trimEnd),
        join = 'flight:joined(loop)',
        additive = string.format('flight:toAdditive(flight, {time = %.2f})', self.referenceTime),
    }
    local lines = {
        "local path = animation3d.newTrack({target = 'Plane', property = 'position', type = 'vec3', times = times, values = values})",
        "local flight = animation3d.newClip({name = 'flight', tracks = {path, turn}, events = chimes})",
        'local edited = ' .. calls[self.edit],
        "print(flight:track('Plane', 'position').keyCount, edited.memorySize)",
        'player.clip = edited',
    }
    if self.edit == 'additive' then
        lines[4] = string.format('pose:sample(flight, %.2f)', self.referenceTime)
        lines[5] = string.format('pose:sampleAdditive(edited, player.time, {weight = %.2f})', self.weight)
    end
    return table.concat(lines, '\n')
end

function ClipEditing.describe(clip)
    local track = clip:track('Plane', 'position')
    return string.format('%d keys, %.1f KB, %.2f s, %d events, %s', track.keyCount, clip.memorySize / 1024, clip.duration, #clip.events, track.storage)
end

function ClipEditing:update(dt)
    ClipEditing.super.update(self, dt)
    for _, view in ipairs(self.views) do
        local player = view.player
        player:update(dt)
        if view == self.views[2] and self.edit == 'additive' then
            local added = self:addedOver(player.clip, player.time)
            view.position = added.position
            view.plane.transform = m.compose(added.position, added.rotation)
        else
            view.position = player:value('Plane', 'position')
            view.plane.transform = m.compose(view.position, player:value('Plane', 'rotation'))
        end
        view.glow = math.max(view.glow - dt, 0)
        local glowing = view.glow > 0
        if glowing ~= view.glowing then
            view.glowing = glowing
            view.plane.materials = self.planeMaterials[glowing and 2 or 1]
        end
    end
    self:followDifference()
    local gap = self.gap and string.format(', at most %.2f cm off a key of the original on any axis', self.gap * 100) or ''
    self:status(string.format('Original %s. Edited %s%s.', self.originalText, self.editedText, gap))
end

function ClipEditing:draw()
    self:drawDifference()
end

-- The name of an edit as the stepper shows it.
function ClipEditing.editText(id)
    for _, edit in ipairs(ClipEditing.edits) do
        if edit.id == id then
            return edit.text
        end
    end
end

-- The labels of the additive clip name the reference pose and the plane that flies the difference over it, and show only while the right plane plays the additive clip.
function ClipEditing:followDifference()
    local additive = self.edit == 'additive' and self.views[2].position ~= nil
    Stage3D.showLabel(self.referenceLabel, additive)
    Stage3D.showLabel(self.differenceLabel, additive)
    if additive then
        Stage3D.moveLabel(self.referenceLabel, self.original:track('Plane', 'position'):sample(self.referenceTime))
        Stage3D.moveLabel(self.differenceLabel, self.views[2].position)
    end
end

-- The line from the reference pose to the plane of the additive clip, which is the difference that the clip adds at this time.
function ClipEditing:drawDifference()
    local plane = self.views[2].position
    if self.edit ~= 'additive' or not plane then
        return
    end
    local eye = self:eye(2)
    local reference = self.original:track('Plane', 'position'):sample(self.referenceTime)
    local fromX, fromY, fromDepth = eye:project(reference)
    local toX, toY, toDepth = eye:project(plane)
    if fromDepth <= 0 or toDepth <= 0 then
        return
    end
    graphics2d.drawLine(fromX, fromY, toX, toY, 3, Test.warm, {layer = 50})
end

return ClipEditing
