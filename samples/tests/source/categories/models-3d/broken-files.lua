-- Broken files: glTF files that the reader refuses, each with the sentence that names the file and what is wrong with it, next to a cottage that reads well. One file names an accessor it does not have, one a buffer that is not in the package, one a buffer outside the package, one has a node that is its own ancestor, one requires pictures in a format the engine does not read, and one is a picture with the extension of a model. The person steps through the files, read on the frame thread or in the background, and a refused file shows a red crate in place of the model with the sentence of the reader over it.
local gltf = require('haylen.gltf')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Model = require('categories.models-3d.model')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local shapes = require('categories.graphics-3d.shapes')

local BrokenFiles = haylen.class('BrokenFiles', Stage3D)

-- The files the person steps through, the cottage that reads well first.
BrokenFiles.files = {
    {id = 'models-3d/cottage.glb', text = 'A cottage that reads well'},
    {id = 'models-3d/broken/missing-accessor.gltf', text = 'An accessor it does not have'},
    {id = 'models-3d/broken/missing-buffer.gltf', text = 'A buffer missing from the package'},
    {id = 'models-3d/broken/outside-package.gltf', text = 'A buffer outside the package'},
    {id = 'models-3d/broken/node-loop.gltf', text = 'A node that is its own ancestor'},
    {id = 'models-3d/broken/avif-texture.gltf', text = 'Pictures in the AVIF format'},
    {id = 'models-3d/broken/not-a-model.glb', text = 'A picture named as a model'},
}

-- The room of the plate of the sentence at the top of the play area.
BrokenFiles.margin = 16
BrokenFiles.padding = 14
BrokenFiles.textSize = 19

BrokenFiles.code = [[
local done, document = pcall(gltf.read, 'models-3d/broken/missing-buffer.gltf')
if not done then
    print(document) -- the sentence of the reader
end
local document, failure = gltf.readAsync(path):await()]]

function BrokenFiles:enter()
    local world = self:renderWorld()
    self.results = Results(self.entry.code)
    self.background = false
    self.path = BrokenFiles.files[2].id
    self.spin = 0
    self.crate = world:add({mesh = shapes.box(0.9), materials = {graphics3d.newMaterial({baseColor = {r = 0.85, g = 0.24, b = 0.2, a = 1}, roughness = 0.6})}, transform = m.compose({0, 0.45, 0})})
    self:checkEvery()
    self:read()
    self.orbit:frame(m.box({-1.4, 0, -1.4}, {1.4, 2, 1.4}))

    self:frame({
        hint = 'A file that the reader refuses never shows half a model. The sentence names the file and what is wrong, and the app keeps running, so it can show something else in its place.',
        controls = {
            ui.formField{label = 'File', ui.stepper{id = 'file', items = BrokenFiles.files, selected = self.path, wrap = true, onChange = function(event) self:choose(event.value) end}},
            ui.toggle{id = 'background', text = 'Read in the background', checked = false, onChange = function(event) self:readIn(event.checked) end},
        },
    })
end

-- Every broken file fails with a sentence that names it, and the cottage reads.
function BrokenFiles:checkEvery()
    for _, file in ipairs(BrokenFiles.files) do
        local done, result = pcall(gltf.read, file.id)
        local name = file.id:match('[^/]+$')
        if file.id == BrokenFiles.files[1].id then
            self.results:set(file.id, done and 'pass' or 'fail', 'The cottage reads', done and string.format('It holds %d nodes.', #result.nodes) or tostring(result))
        else
            local named = not done and tostring(result):find(name, 1, true) ~= nil
            self.results:set(file.id, named and 'pass' or 'fail', 'The reader refuses ' .. name, done and 'The file read without an error.' or tostring(result))
        end
    end
end

function BrokenFiles:choose(path)
    self.path = path
    self:read()
end

function BrokenFiles:readIn(background)
    self.background = background
    self:read()
end

-- Reads the file the stepper names, on the frame thread with `gltf.read` or in the background with `gltf.readAsync`.
function BrokenFiles:read()
    local path = self.path
    if not self.background then
        local done, result = pcall(gltf.read, path)
        self:show(path, done and result or nil, not done and result or nil)
        return
    end
    self:show(path, nil, nil)
    self:spawn(function()
        local document, failure = gltf.readAsync(path):await()
        if path == self.path then
            self:show(path, document, failure)
        end
    end)
end

-- Shows the model of a document that read, or the red crate and the sentence of the reader.
function BrokenFiles:show(path, document, failure)
    if self.model then
        self.model:remove()
        self.model = nil
    end
    self.failure = failure and tostring(failure) or nil
    self.waiting = not document and not failure
    self.crate.visible = self.failure ~= nil
    if document then
        self.model = Model(document, {world = self:renderWorld()})
    end
    self:showCode()
end

-- The card follows the file and the way it is read.
function BrokenFiles:showCode()
    local lines
    if self.background then
        lines = {
            string.format("local document, failure = gltf.readAsync('%s'):await()", self.path),
            'if not document then',
            '    print(failure) -- the sentence of the reader',
            'end',
        }
    else
        lines = {
            string.format("local done, document = pcall(gltf.read, '%s')", self.path),
            'if not done then',
            '    print(document) -- the sentence of the reader',
            'end',
        }
    end
    lines[#lines + 1] = self.failure and "world:add({mesh = crate, materials = {red}})" or 'local model = Model(document, {world = world})'
    local text = table.concat(lines, '\n')
    if text ~= self.shownCode then
        self.shownCode = text
        self:setCode(text)
    end
end

function BrokenFiles:update(dt)
    BrokenFiles.super.update(self, dt)
    self.spin = self.spin + dt * 0.6
    self.crate.transform = m.compose({0, 0.45, 0}, m.fromAxisAngle(m.vec3(0, 1, 0), self.spin))
    local passed, failed = self.results:count('pass'), self.results:count('fail')
    local state = self.waiting and 'reading' or (self.failure and 'refused' or 'read')
    self:status(string.format('%s: %s, checks %d passed and %d failed', self.path:match('[^/]+$'), state, passed, failed))
end

function BrokenFiles:render()
    if self.model then
        self.model:sync()
    end
    BrokenFiles.super.render(self)
end

-- The sentence of the reader shows on a plate at the top of the play area, as wide as the area.
function BrokenFiles:draw(area)
    if not self.failure then
        return
    end
    local stage = self.stage
    local margin, padding = BrokenFiles.margin, BrokenFiles.padding
    local width = stage.width - margin * 2
    local _, height = graphics2d.measureText(nil, self.failure, {size = BrokenFiles.textSize, maxWidth = width - padding * 2})
    graphics2d.drawShape({stage.x + margin, stage.y + margin, width, height + padding * 2}, {kind = 'rectangle', radius = 10, color = '#E0301820', borderWidth = 2, borderColor = Test.red, layer = 40})
    graphics2d.drawText(nil, self.failure, stage.x + margin + padding, stage.y + margin + padding, {size = BrokenFiles.textSize, maxWidth = width - padding * 2, color = Test.ink, layer = 41})
end

return BrokenFiles
