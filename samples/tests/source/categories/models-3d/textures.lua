-- Textures and samplers: five blocks of one glTF file with pictures on their faces. The first four show one small picture of flowers through the four samplers of the file, nearest and linear filters over the whole face, and the wraps repeat and mirror over three copies across it, and the fifth shows a smiling sun that the file keeps as a WebP picture with a PNG picture for readers without WebP. The person turns the samplers of the file off to see the defaults of the engine instead, reads the PNG picture in place of the WebP one, and picks a block to show its texture on the card.
local gltf = require('haylen.gltf')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local ui = require('haylen.ui')

local Model = require('categories.models-3d.model')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')

local Textures = haylen.class('Textures', Stage3D)

Textures.file = 'models-3d/textures.glb'
Textures.blockCenter = 0.6
Textures.blockSize = 0.8

Textures.code = [[
local source = document.textures[1]
local picture = document:decodeImage(source.source)
-- The sampler has magFilter "nearest", minFilter "nearest" and wrapS "clampToEdge".
local texture = graphics.newTexture(picture, {filter = 'nearest', wrap = 'clamp', mipmaps = false})
local material = graphics3d.newMaterial({baseColorTexture = texture})]]

function Textures:enter()
    self.document = gltf.read(Textures.file)
    self.samplers = true
    self.webp = true
    self.picked = 1
    self.results = Results(self.entry.code)
    self:build()
    self.orbit:frame(m.box({-2.8, 0, -0.6}, {2.8, 1.2, 0.6}))

    self:frame({
        hint = 'Nearest keeps every texel of the small picture as a hard square and linear blends them smoothly. Repeat lays three copies of the picture across a face and mirror flips every other copy, so the edges of two copies meet. The fifth block shows the WebP picture of the file, or its gray PNG picture for readers without WebP.',
        act = 'Pick a block',
        controls = {
            ui.toggle{id = 'samplers', text = 'Samplers of the file', checked = true, onChange = function(event) self:choose('samplers', event.checked) end},
            ui.toggle{id = 'webp', text = 'Read the WebP picture', checked = true, onChange = function(event) self:choose('webp', event.checked) end},
        },
    })
    self:showCode()
    self:check()
end

-- Makes the model again with its textures read the way the toggles say.
function Textures:build()
    if self.model then
        self.model:remove()
    end
    self.model = Model(self.document, {world = self:renderWorld(), samplers = self.samplers, webp = self.webp})
end

function Textures:choose(key, value)
    self[key] = value
    self:build()
    self:showCode()
end

-- The WebP picture of the file decodes to the size of the sun and its PNG picture to the size of the gray squares.
function Textures:check()
    local texture = self.document.textures[5]
    local webp = self.document.images[texture.extensions.EXT_texture_webp.source + 1]
    local sun = self.document:decodeImage(webp)
    local fallback = self.document:decodeImage(texture.source)
    self.results:set('webp', sun.width == 32 and webp.mimeType == 'image/webp' and 'pass' or 'fail', 'The WebP picture of the file decodes', string.format('The picture "%s" decoded to %d by %d pixels.', webp.mimeType, sun.width, sun.height))
    self.results:set('fallback', fallback.width == 32 and 'pass' or 'fail', 'The PNG picture beside it decodes too', string.format('The picture "%s" decoded to %d by %d pixels.', texture.source.mimeType, fallback.width, fallback.height))
end

-- A tap or the action button picks the block that the ray meets.
function Textures:act(ray)
    local half = Textures.blockSize / 2
    for index, source in ipairs(self.document.textures) do
        local center = self.model:find(source.name).worldPosition + m.vec3(0, Textures.blockCenter, 0)
        if ray:cast(m.box(center - m.vec3(half, half, half), center + m.vec3(half, half, half))) then
            self.picked = index
            self:showCode()
            return
        end
    end
end

-- The card shows how the texture of the picked block is read and made.
function Textures:showCode()
    local source = self.document.textures[self.picked]
    local sampler = source.sampler
    local sampling = self.model:sampling(source)
    local lines = {string.format('local source = document.textures[%d] -- "%s"', self.picked, source.name)}
    if source.extensions and source.extensions.EXT_texture_webp and self.webp then
        lines[#lines + 1] = 'local image = document.images[source.extensions.EXT_texture_webp.source + 1]'
        lines[#lines + 1] = "local picture = document:decodeImage(image) -- \"image/webp\""
    else
        lines[#lines + 1] = 'local picture = document:decodeImage(source.source)'
    end
    lines[#lines + 1] = string.format('-- The sampler has magFilter "%s", minFilter "%s" and wrapS "%s".', sampler and sampler.magFilter or 'none', sampler and sampler.minFilter or 'none', sampler and sampler.wrapS or 'none')
    lines[#lines + 1] = string.format("local texture = graphics.newTexture(picture, {filter = '%s', wrap = '%s', mipmaps = %s})", sampling.filter, sampling.wrap, tostring(sampling.mipmaps))
    lines[#lines + 1] = 'local material = graphics3d.newMaterial({baseColorTexture = texture})'
    local text = table.concat(lines, '\n')
    if text ~= self.shownCode then
        self.shownCode = text
        self:setCode(text)
    end
end

function Textures:update(dt)
    Textures.super.update(self, dt)
    local source = self.document.textures[self.picked]
    local texture = self.model.textures[source.index + 1]
    local sampling = self.model:sampling(source)
    self:status(string.format('%s: %d by %d texels, filter %s, wrap %s, %d textures made', source.name, texture.width, texture.height, sampling.filter, sampling.wrap, #self.model.textures))
end

function Textures:render()
    self.model:sync()
    Textures.super.render(self)
end

-- Each block shows its name under it, the picked one in the warm color.
function Textures:draw(area)
    for index, source in ipairs(self.document.textures) do
        local x, y, depth = self:eye():project(self.model:find(source.name).worldPosition + m.vec3(0, -0.05, 0.55))
        if depth > 0 then
            local picked = index == self.picked
            Test.caption(source.name, x, y + 8, {size = 18, color = picked and Test.warm or Test.ink, anchor = {0.5, 0}, wrap = false, layer = 40})
            if picked then
                graphics2d.drawCircle(x, y, 5, Test.warm, {layer = 40})
            end
        end
    end
end

return Textures
