-- Material files: one teapot that draws with the material of a `.material3d` file, which the person switches with a tap or in the panel. Every look is a few lines of JSON in the content of the app, so the script loads another file and changes no value. The code card shows the call and the text of the file itself.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')

local MaterialFiles = haylen.class('MaterialFiles', Stage3D)

MaterialFiles.yaw = math.rad(-20)
MaterialFiles.pitch = math.rad(20)
MaterialFiles.bounds = m.box3d({-0.85, 0, -0.55}, {0.85, 1, 0.55})
MaterialFiles.files = {{id = 'glaze', text = 'Glaze'}, {id = 'gold', text = 'Gold'}, {id = 'leather', text = 'Leather'}, {id = 'velvet', text = 'Velvet'}, {id = 'marble', text = 'Marble'}}

function MaterialFiles:enter()
    self:look({bounds = MaterialFiles.bounds, yaw = MaterialFiles.yaw, pitch = MaterialFiles.pitch})
    self:ground()
    self.looks = {}
    for index, file in ipairs(MaterialFiles.files) do
        local path = MaterialFiles.pathOf(file.id)
        self.looks[index] = {id = file.id, path = path, material = assets.load(path), text = assets.text(path)}
    end

    local data = graphics3d.primitives.teapot({size = 0.9, segments = 24})
    self.teapot = self:renderWorld():add({mesh = graphics3d.newMesh(data, {pickable = true}), materials = {self.looks[1].material}, transform = m.compose({0, -data.box.min.y, 0})})
    self.nameTag = self:label({text = MaterialFiles.nameOf(self.looks[1]), at = m.vec3(0, 0.95, 0), around = MaterialFiles.bounds, side = 'above'})
    self:show(1)
    self:frame({
        hint = 'The script never changes a value of the material, it only loads another file. In development, a saved file changes the teapot at once.',
        act = 'Show the next file',
        controls = {
            ui.formField{label = 'File', ui.stepper{id = 'file', items = MaterialFiles.files, selected = self.looks[1].id, loop = true, onChange = function(event) self:showFile(event.selected) end}},
        },
    })
end

function MaterialFiles.pathOf(id)
    return 'materials-3d/' .. id .. '.material3d'
end

function MaterialFiles.nameOf(look)
    return look.path:match('[^/]+$')
end

-- Draws the teapot with the material of a file and shows the text of the file in the card.
function MaterialFiles:show(index)
    local look = self.looks[index]
    self.shown = index
    self.teapot.materials = {look.material}
    Stage3D.setLabel(self.nameTag, MaterialFiles.nameOf(look))
    self:setCode(string.format("teapot.materials = {assets.load('%s')}\n%s", look.path, look.text))
end

function MaterialFiles:showFile(id)
    for index, look in ipairs(self.looks) do
        if look.id == id then
            self:show(index)
        end
    end
end

-- A tap on the teapot or the action button shows the next file.
function MaterialFiles:act(ray)
    if not self:renderWorld():raycast(ray) then
        return
    end
    local index = self.shown % #self.looks + 1
    self:set('file', {selected = self.looks[index].id})
    self:show(index)
end

function MaterialFiles:update(dt)
    MaterialFiles.super.update(self, dt)
    self:status(string.format('The teapot draws with %s, file %d of %d', MaterialFiles.nameOf(self.looks[self.shown]), self.shown, #self.looks))
end

return MaterialFiles
