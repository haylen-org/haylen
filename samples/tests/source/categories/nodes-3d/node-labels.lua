-- The labels that the tests of 3D nodes pin to their nodes: small GUIs of rich text anchored to a node or a point through `graphics3d.newAnchor`, so the name and the numbers of each part stand next to it at every turn of the camera and hide with the node. A label is written again only when its text changes.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local ui = require('haylen.ui')

local NodeLabels = haylen.class('NodeLabels3D')

-- The colors of the labels and the legends, one for each level of a tree of nodes, so a label and the part it names share their color.
NodeLabels.levels = {'#FF6FDCA0', '#FFFFC93C', '#FF8FB0FF', '#FFF59AB8', '#FFC9A0FF', '#FFF59A3C'}

-- The room around the text of a label, in the units of the UI.
NodeLabels.padding = {6, 12}

-- The labels of the owner `owner`, which end with it, seen through the camera `camera`.
function NodeLabels:init(owner, camera)
    self.owner = owner
    self.camera = camera
    self.labels = {}
end

-- Pins a label to `target`, a node, a mesh instance or a point, and returns it. The table `options` takes the first `text`, the `offset` in meters of the world, the `pivot` of the label that sits on the point, `(0.5, 1)` by default, and `scaleDistance`, the distance in meters at which the label keeps its size.
function NodeLabels:add(target, options)
    local gui = ui.mount(ui.panel{padding = NodeLabels.padding, ui.richText{id = 'text', text = options.text, font = 'caption', wrap = false}}, {owner = self.owner})
    local anchor = graphics3d.newAnchor(self.camera, target, {offset = options.offset, pivot = options.pivot, scaleDistance = options.scaleDistance or 0, minScale = 0.7, maxScale = 1})
    gui:anchorTo(anchor)
    local label = {gui = gui, anchor = anchor, text = options.text}
    self.labels[#self.labels + 1] = label
    return label
end

-- Writes the text of a label when it differs from what the label shows.
function NodeLabels.write(label, text)
    if label.text == text then
        return
    end
    label.text = text
    label.gui:set('text', {text = text})
end

-- Shows or hides a label.
function NodeLabels.show(label, visible)
    if label.gui.visible ~= visible then
        label.gui.visible = visible
    end
end

-- Takes a label off the screen for good.
function NodeLabels:remove(label)
    for index, entry in ipairs(self.labels) do
        if entry == label then
            table.remove(self.labels, index)
            break
        end
    end
    label.gui:unmount()
end

return NodeLabels
