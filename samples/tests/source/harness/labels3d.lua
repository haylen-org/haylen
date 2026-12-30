-- The labels of a 3D scene: every name and note that a test of 3D pins to a point of its world goes through one layout, the callouts of the stage, the names of its handles and the labels of nodes alike, so no label lies over another, over a point that another label names or past the edge of the free part of the view, on a wide window and on the short view of a phone alike. Each label is a small GUI of rich text that an anchor of the camera holds beside the point it names, joined to the point by a leader line. In every frame the labels of a pane take their places one after the other, each at the place with the shortest leader around what it names that stays clear, and a label keeps its place while that place stays clear, so labels never jump while the camera turns.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Test = require('harness.test')

local Labels3D = haylen.class('Labels3D')

-- The room in points between a label and what it names, between two labels and between a label and the edge of the free view, and the widest a label grows before its text wraps. Its text grows as far as the frame of the test, so the labels leave the scene in sight.
Labels3D.gap = 12
Labels3D.spacing = 6
Labels3D.margin = 6
Labels3D.width = 260

-- The room around the text of a label, in the units of the UI, and the radius in meters around a point that a label keeps clear of by default.
Labels3D.padding = {5, 10}
Labels3D.reach = 0.15

-- The places a label tries: the sides of what it names, the farther distances in points past the gap, and the steps of a label along a side, each the size of the label, so labels that name points close together stack beside each other.
Labels3D.sides = {'right', 'left', 'above', 'below'}
Labels3D.distances = {0, 48, 144}
Labels3D.shifts = {0, 1, -1, 2, -2, 3, -3, 4, -4}

-- The labels of the owner `owner`, which end with it, seen through the camera `eye` unless a label names a camera of its own.
function Labels3D:init(owner, eye)
    self.owner = owner
    self.eye = eye
    self.labels = {}
end

-- Pins a label to a point and returns it. The table `options` takes the `text`, rich text that may wrap, what it names, either the point `at` or the `node` whose origin it names and with which it hides, the box `around` in the world that the label stays off, or the `box` around the point that it stays off, which moves with a node, such as the post of a lantern over its foot, or else the `size`, the radius in meters around the point that it stays off, and `ring`, a radius in points that it also stays off, such as the ring of a handle. The `side` names the side it tries first, `'right'` by default, `pane` the pane it shows in, the first by default, `eye` its camera, and `scaleDistance` the distance in meters at which it keeps its size, so it shrinks farther away.
function Labels3D:add(options)
    local eye = options.eye or self.eye
    local target = options.node or options.at
    local anchor = graphics3d.newAnchor(eye, target, {leader = true, pivot = m.vec2(0, 0.5), scaleDistance = options.scaleDistance or 0, minScale = 0.7, maxScale = 1})
    local gui = ui.mount(ui.panel{id = 'plate', padding = Labels3D.padding, maxWidth = Labels3D.width, maxTextScale = Test.frameTextScale, ui.richText{id = 'text', text = options.text, font = 'caption', wrap = true}}, {owner = self.owner})
    gui:anchorTo(anchor)
    local label = {
        anchor = anchor,
        gui = gui,
        eye = eye,
        text = options.text,
        at = options.at,
        node = options.node,
        around = options.around,
        box = options.box,
        size = options.size or Labels3D.reach,
        ring = options.ring or 0,
        guard = nil,
        side = options.side or 'right',
        pane = options.pane or 1,
        visible = true,
        crowded = false,
        place = nil,
    }
    self.labels[#self.labels + 1] = label
    return label
end

-- Writes the text of a label when it differs from what the label shows.
function Labels3D.write(label, text)
    if label.text ~= text then
        label.text = text
        label.gui:set('text', {text = text})
    end
end

-- Shows or hides a label, which shows only while what it names lies in the free view.
function Labels3D.show(label, visible)
    label.visible = visible
    if not visible then
        Labels3D.reveal(label, false)
    end
end

-- Shows or hides the GUI of a label when it differs.
function Labels3D.reveal(label, shown)
    if label.gui.visible ~= shown then
        label.gui.visible = shown
    end
end

-- Moves the point that a label of a point names, such as a handle that the person drags.
function Labels3D.move(label, at)
    label.at = at
    label.anchor.target = at
end

-- Keeps what every label names in its place in the world after the origin of the world moved by the `DVec3` `offset`. A label of a node follows its node by itself.
function Labels3D:shiftOrigin(offset)
    for _, label in ipairs(self.labels) do
        if label.around then
            label.around = m.box3d(offset:rebase(label.around.min), offset:rebase(label.around.max))
        end
        if not label.node then
            Labels3D.move(label, offset:rebase(label.at))
        end
    end
end

-- Takes a label off the screen for good.
function Labels3D:remove(label)
    for index, entry in ipairs(self.labels) do
        if entry == label then
            table.remove(self.labels, index)
            break
        end
    end
    label.gui:close()
end

-- The point of the world that a label names now, or `nil` while its node is gone or hidden.
function Labels3D.pointOf(label)
    local node = label.node
    if not node then
        return label.at
    end
    if not node.valid or not node.worldVisible then
        return nil
    end
    return node.worldPosition
end

-- The rectangle of the screen that the eight corners of a box cover through the camera `eye`, or `nil` when a corner lies behind the camera.
function Labels3D.screenBox(eye, box)
    local left, top, right, bottom = math.huge, math.huge, -math.huge, -math.huge
    for _, x in ipairs({box.min.x, box.max.x}) do
        for _, y in ipairs({box.min.y, box.max.y}) do
            for _, z in ipairs({box.min.z, box.max.z}) do
                local sx, sy, depth = eye:project(m.vec3(x, y, z))
                if depth <= 0 then
                    return nil
                end
                left, top, right, bottom = math.min(left, sx), math.min(top, sy), math.max(right, sx), math.max(bottom, sy)
            end
        end
    end
    return m.rect2d(left, top, right - left, bottom - top)
end

-- The box in the world around the point that a label names, from its own box around the point or from its radius.
function Labels3D.boxAround(label, point)
    local box = label.box
    if box then
        return m.box3d(point + box.min, point + box.max)
    end
    local reach = m.vec3(label.size, label.size, label.size)
    return m.box3d(point - reach, point + reach)
end

-- The rectangle of the screen that a label keeps clear around the point it names, from the box it names or the box around its point, grown by its ring and by the rectangle of the screen in its field `guard` while one is set, such as the arrows of the gizmo of a selected handle, with the point on the screen, or `nil` while the point lies behind the camera.
function Labels3D.keepOf(label, point)
    local eye = label.eye
    local x, y, depth = eye:project(point)
    if depth <= 0 then
        return nil
    end
    local covered = Labels3D.screenBox(eye, label.around or Labels3D.boxAround(label, point))
    if not covered then
        return nil
    end
    local ring = label.ring
    local left, top = math.min(covered.x, x - ring), math.min(covered.y, y - ring)
    local right, bottom = math.max(covered.x + covered.width, x + ring), math.max(covered.y + covered.height, y + ring)
    local guard = label.guard
    if guard then
        left, top = math.min(left, guard.x), math.min(top, guard.y)
        right, bottom = math.max(right, guard.x + guard.width), math.max(bottom, guard.y + guard.height)
    end
    return m.rect2d(left, top, right - left, bottom - top), x, y
end

-- The place of a label of `width` by `height` on a side of the rectangle `keep` that it stays off, at a distance past the gap and shifted along the side by steps of its own size: the rectangle it covers, the point of the screen where its pivot sits and the pivot.
function Labels3D.candidate(keep, x, y, width, height, side, distance, shift)
    local gap = Labels3D.gap + distance
    if side == 'right' or side == 'left' then
        local middle = y + shift * (height + Labels3D.spacing)
        local edge = side == 'right' and keep.x + keep.width + gap or keep.x - gap
        local left = side == 'right' and edge or edge - width
        return m.rect2d(left, middle - height / 2, width, height), edge, middle, m.vec2(side == 'right' and 0 or 1, 0.5)
    end
    local center = x + shift * (width / 2 + Labels3D.spacing)
    local edge = side == 'above' and keep.y - gap or keep.y + keep.height + gap
    local top = side == 'above' and edge - height or edge
    return m.rect2d(center - width / 2, top, width, height), center, edge, m.vec2(0.5, side == 'above' and 1 or 0)
end

-- How much of the rectangle `rect` lies over the rectangles of `taken`, each grown by the spacing, as an area, which is 0 for a clear place.
function Labels3D.overlap(rect, taken)
    local spacing = Labels3D.spacing
    local area = 0
    for _, other in ipairs(taken) do
        local width = math.min(rect.x + rect.width, other.x + other.width + spacing) - math.max(rect.x, other.x - spacing)
        local height = math.min(rect.y + rect.height, other.y + other.height + spacing) - math.max(rect.y, other.y - spacing)
        if width > 0 and height > 0 then
            area = area + width * height
        end
    end
    return area
end

-- Whether the rectangle lies inside the free view, clear of its edge by the margin.
function Labels3D.inside(rect, free)
    local margin = Labels3D.margin
    return rect.x >= free.x + margin and rect.y >= free.y + margin and rect.x + rect.width <= free.x + free.width - margin and rect.y + rect.height <= free.y + free.height - margin
end

-- The order of the sides that a label tries, its own side first.
function Labels3D.sideOrder(first)
    local order = {first}
    for _, side in ipairs(Labels3D.sides) do
        if side ~= first then
            order[#order + 1] = side
        end
    end
    return order
end

-- Places the labels of the pane `pane` inside the rectangle `free` of the screen, the part of the view that the overlays leave, and hides the labels whose point lies outside it: first the place of the last frame while it stays clear and came from the size of the text, then every place from the nearest out, on each side from the side of the label on, then the nearest place just past what is taken, and else the place inside the free view that lies least over the others, which marks the label crowded.
function Labels3D:place(pane, free)
    local shown = {}
    for _, label in ipairs(self.labels) do
        if label.pane == pane then
            local point = label.visible and Labels3D.pointOf(label)
            local keep, x, y
            if point then
                keep, x, y = Labels3D.keepOf(label, point)
            end
            local onView = keep ~= nil and x >= free.x and y >= free.y and x <= free.x + free.width and y <= free.y + free.height
            if onView then
                shown[#shown + 1] = {label = label, point = point, keep = keep, x = x, y = y}
            else
                label.crowded = false
            end
            Labels3D.reveal(label, onView)
        end
    end

    local placed = {}
    for index, entry in ipairs(shown) do
        local taken = {}
        for other, each in ipairs(shown) do
            if other ~= index then
                taken[#taken + 1] = each.keep
            end
        end
        for _, rect in ipairs(placed) do
            taken[#taken + 1] = rect
        end
        local rect = Labels3D.placeOne(entry, free, taken)
        if rect then
            placed[#placed + 1] = rect
        end
    end
end

-- Places one label inside the free view clear of the rectangles of `taken`, which hold what the other labels name and the labels placed before it, and returns the rectangle it covers.
function Labels3D.placeOne(entry, free, taken)
    local label = entry.label
    local bounds = label.gui:bounds('plate')
    local search = {entry = entry, free = free, taken = taken, width = bounds and bounds.width or Labels3D.width, height = bounds and bounds.height or 32, best = nil, bestArea = math.huge}

    local last = label.place
    local chosen = last and last.measured and Labels3D.try(search, last.side, last.distance, last.shift)
    if not chosen then
        local order = Labels3D.sideOrder(label.side)
        chosen = Labels3D.search(search, order) or Labels3D.searchPast(search, order)
    end

    label.crowded = chosen == nil
    chosen = chosen or search.best
    if not chosen then
        return nil
    end
    chosen.measured = bounds ~= nil
    label.place = chosen
    Labels3D.pin(label, entry.point, chosen)
    return chosen.rect
end

-- The first clear place from the nearest out, on each side in the order of `order`.
function Labels3D.search(search, order)
    for _, distance in ipairs(Labels3D.distances) do
        for _, shift in ipairs(Labels3D.shifts) do
            for _, side in ipairs(order) do
                local place = Labels3D.try(search, side, distance, shift)
                if place then
                    return place
                end
            end
        end
    end
    return nil
end

-- The nearest place just past one of the rectangles that are taken, which a label takes where the steps of the distances leave it a little over one or past the edge of the view.
function Labels3D.searchPast(search, order)
    local best = nil
    for _, side in ipairs(order) do
        for _, other in ipairs(search.taken) do
            local distance = Labels3D.distancePast(search.entry.keep, other, side)
            if distance > 0 and (not best or distance < best.distance) then
                best = Labels3D.try(search, side, distance, 0) or best
            end
        end
    end
    return best
end

-- The distance past the gap at which a label on a side of the rectangle `keep` clears the rectangle `other` by the spacing.
function Labels3D.distancePast(keep, other, side)
    local room = Labels3D.spacing - Labels3D.gap
    if side == 'right' then
        return other.x + other.width - keep.x - keep.width + room
    elseif side == 'left' then
        return keep.x - other.x + room
    elseif side == 'above' then
        return keep.y - other.y + room
    end
    return other.y + other.height - keep.y - keep.height + room
end

-- The place on a side at a distance and a shift when it lies inside the free view clear of everything taken, and otherwise `nil`, while the search keeps the place inside the free view that lies least over what is taken.
function Labels3D.try(search, side, distance, shift)
    local entry = search.entry
    local rect, x, y, pivot = Labels3D.candidate(entry.keep, entry.x, entry.y, search.width, search.height, side, distance, shift)
    if not Labels3D.inside(rect, search.free) then
        return nil
    end
    local place = {side = side, distance = distance, shift = shift, rect = rect, x = x, y = y, pivot = pivot}
    local area = Labels3D.overlap(rect, search.taken)
    if area == 0 then
        return place
    end
    if area < search.bestArea then
        search.best, search.bestArea = place, area
    end
    return nil
end

-- Holds the pivot of the GUI of a label at a point of the screen through the offset of its anchor, at the depth of the point it names, so the leader runs from the label to that point.
function Labels3D.pin(label, point, place)
    local eye = label.eye
    local depth = (point - eye.position):dot(eye.forward)
    local ray = eye:ray(place.x, place.y)
    local onScreen = ray:at(depth / math.max(ray.direction:dot(eye.forward), 1.0e-3))
    label.anchor.offset = onScreen - point
    label.anchor.pivot = place.pivot
end

-- Whether every label of the pane that shows drew once, so the layout places it by the size of its text.
function Labels3D:isMeasured(pane)
    for _, label in ipairs(self.labels) do
        if label.pane == pane and label.gui.visible and not label.gui:bounds('plate') then
            return false
        end
    end
    return true
end

-- Whether a shown label of the pane found no place clear of the others.
function Labels3D:isCrowded(pane)
    for _, label in ipairs(self.labels) do
        if label.pane == pane and label.crowded then
            return true
        end
    end
    return false
end

return Labels3D
