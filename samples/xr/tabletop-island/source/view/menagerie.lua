-- The animals on the screen: one batch for each kind, whose copies the frames move in one call, with the balloon that brings each sheep.
local assets = require('haylen.assets')
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')

local Menagerie = haylen.class('Menagerie')

Menagerie.kinds = {'sheep', 'duck', 'crab', 'gull', 'whale', 'balloon'}

-- The most copies of a kind that the needs of the residents ever bring.
Menagerie.most = 8

-- The yellow of a duckling over the white of its mother.
Menagerie.duckling = {1, 0.86, 0.36, 1}

-- Where the string of the balloon holds the sheep, over its back.
Menagerie.back = 0.0235

function Menagerie:init(world, island)
    self.world, self.island = world, island
    self.material = graphics3d.newMaterial({shader = assets.shader('shaders/resident.shader')})
    self.herds = {}
    for _, name in ipairs(Menagerie.kinds) do
        self.herds[name] = {
            count = 0,
            instance = world:add({mesh = assets.load('models/' .. name .. '.glb').meshes[1], materials = {self.material}, visible = false}),
            matrices = collections.newFloatBuffer(16 * Menagerie.most),
            data = collections.newFloatBuffer(4 * Menagerie.most),
            tints = collections.newFloatBuffer(4 * Menagerie.most, 1),
            visible = collections.newFloatBuffer(Menagerie.most),
        }
    end
end

-- Writes the matrix of an animal that turns around the up axis, then lifts its head by `pitch` and leans to its side by `roll`.
function Menagerie.place(matrices, copy, x, y, z, turn, pitch, roll, size)
    local ct, st = math.cos(turn), math.sin(turn)
    local cp, sp = math.cos(pitch), math.sin(pitch)
    local cr, sr = math.cos(roll), math.sin(roll)
    local first = copy * 16
    matrices:set(first + 1, (ct * cr + st * sp * sr) * size, cp * sr * size, (ct * sp * sr - st * cr) * size, 0)
    matrices:set(first + 5, (st * sp * cr - ct * sr) * size, cp * cr * size, (st * sr + ct * sp * cr) * size, 0)
    matrices:set(first + 9, st * cp * size, -sp * size, ct * cp * size, 0, x, y, z, 1)
end

function Menagerie:show(name, resident, x, y, z, turn, pitch, roll, size)
    local herd = self.herds[name]
    if herd.count == Menagerie.most then
        return
    end
    local copy = herd.count
    herd.count = copy + 1
    Menagerie.place(herd.matrices, copy, x, y, z, turn, pitch, roll, size)
    herd.data:set(copy * 4 + 1, resident.step % 1, resident.pace, resident.hang, 0)
    if name == 'duck' then
        local tint = resident.leader and Menagerie.duckling or {1, 1, 1, 1}
        herd.tints:set(copy * 4 + 1, table.unpack(tint))
    end
end

function Menagerie:update()
    for _, herd in pairs(self.herds) do
        herd.count = 0
    end
    for _, resident in ipairs(self.island.residents.list) do
        local size = resident.size * (resident.shown or 1)
        if size > 0.01 then
            self:show(resident.kind, resident, resident.x, resident.y, resident.z, resident.turn, resident.pitch, resident.roll or 0, size)
        end
        if resident.kind == 'sheep' and resident:hasBalloon() then
            self:show('balloon', resident, resident.x, resident.y + Menagerie.back * resident.size, resident.z, 0, 0.05 * math.sin(resident.age * 1.7), 0.06 * math.sin(resident.age * 1.2), 1)
        end
    end
    for _, herd in pairs(self.herds) do
        herd.instance.visible = herd.count > 0
        if herd.count > 0 then
            for copy = 1, Menagerie.most do
                herd.visible[copy] = copy <= herd.count and 1 or 0
            end
            self.world:setBatch(herd.instance, herd.matrices, {customData = herd.data, tints = herd.tints, visible = herd.visible})
        end
    end
end

return Menagerie
