local Layout = {}
Layout.__index = Layout

Layout.landscapeSize = {1672, 941}
Layout.portraitSize = {1080, 1920}

function Layout.new()
    return setmetatable({}, Layout)
end

function Layout:screenRect(x, y, width, height)
    local scale = self.scale
    return {x = self.x + x * scale, y = self.y + y * scale, width = width * scale, height = height * scale}
end

function Layout:update(safe, landscape)
    if self.landscape == landscape and self.safeX == safe.x and self.safeY == safe.y and self.safeWidth == safe.width and self.safeHeight == safe.height then
        return false
    end

    self.safeX, self.safeY, self.safeWidth, self.safeHeight = safe.x, safe.y, safe.width, safe.height
    self.landscape = landscape
    local size = landscape and Layout.landscapeSize or Layout.portraitSize
    self.scale = math.min(safe.width / size[1], safe.height / size[2])
    self.x = safe.x + (safe.width - size[1] * self.scale) * 0.5
    self.y = safe.y + (safe.height - size[2] * self.scale) * 0.5
    self.bounds = self:screenRect(0, 0, size[1], size[2])
    self.width, self.height = size[1], size[2]

    if landscape then
        self:landscapeParts()
    else
        self:portraitParts()
    end

    return true
end

local function rect(x, y, width, height)
    return {x = x, y = y, width = width, height = height}
end

function Layout:landscapeParts()
    self.status = rect(76, 0, 1540, 84)
    self.navigation = rect(104, 123, 448, 443)
    self.trip = rect(102, 580, 457, 156)
    self.battery = rect(1128, 120, 445, 101)
    self.consumption = rect(1139, 234, 435, 122)
    self.tyres = rect(1148, 369, 432, 200)
    self.assistants = rect(1130, 581, 456, 154)
    self.strip = rect(594, 685, 486, 72)
    self.gauge = {x = 835, y = 395, radius = 284}
    self.road = rect(555, 478, 560, 220)
    self.dock = rect(486, 798, 697, 92)
    self.driver = rect(71, 803, 355, 83)
    self.passenger = rect(1249, 803, 355, 83)
end

function Layout:portraitParts()
    self.status = rect(24, 10, 1032, 90)
    self.navigation = rect(32, 713, 1016, 426)
    self.trip = rect(32, 1545, 1016, 156)
    self.battery = rect(32, 1156, 490, 118)
    self.consumption = rect(540, 1156, 508, 118)
    self.tyres = rect(32, 1292, 490, 235)
    self.assistants = rect(540, 1292, 508, 235)
    self.strip = rect(284, 611, 512, 78)
    self.gauge = {x = 540, y = 368, radius = 253}
    self.road = rect(283, 439, 514, 180)
    self.dock = rect(32, 1726, 1016, 88)
    self.driver = rect(44, 1822, 450, 84)
    self.passenger = rect(586, 1822, 450, 84)
end

return Layout
