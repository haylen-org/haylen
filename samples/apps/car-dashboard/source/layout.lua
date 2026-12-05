local Layout = {}
Layout.__index = Layout

Layout.landscapeSize = {1672, 941}
Layout.portraitSize = {1080, 1920}

function Layout.new()
    return setmetatable({}, Layout)
end

function Layout:rect(x, y, width, height)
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
    self.bounds = self:rect(0, 0, size[1], size[2])

    if landscape then
        self:landscapeParts()
    else
        self:portraitParts()
    end

    return true
end

function Layout:landscapeParts()
    self.status = self:rect(76, 0, 1540, 84)
    self.navigation = self:rect(104, 123, 448, 443)
    self.trip = self:rect(102, 580, 457, 156)
    self.battery = self:rect(1128, 120, 445, 101)
    self.consumption = self:rect(1139, 234, 435, 122)
    self.tyres = self:rect(1148, 369, 432, 200)
    self.assistants = self:rect(1130, 581, 456, 154)
    self.strip = self:rect(594, 685, 486, 72)
    self.gauge = {x = self.x + 835 * self.scale, y = self.y + 395 * self.scale, radius = 286 * self.scale}
    self.road = self:rect(561, 473, 548, 220)
    self.dock = self:rect(486, 798, 697, 92)
    self.driver = self:rect(71, 803, 355, 83)
    self.passenger = self:rect(1249, 803, 355, 83)
end

function Layout:portraitParts()
    self.status = self:rect(24, 10, 1032, 90)
    self.navigation = self:rect(32, 713, 1016, 426)
    self.trip = self:rect(32, 1545, 1016, 156)
    self.battery = self:rect(32, 1156, 490, 118)
    self.consumption = self:rect(540, 1156, 508, 118)
    self.tyres = self:rect(32, 1292, 490, 235)
    self.assistants = self:rect(540, 1292, 508, 235)
    self.strip = self:rect(284, 611, 512, 78)
    self.gauge = {x = self.x + 540 * self.scale, y = self.y + 368 * self.scale, radius = 253 * self.scale}
    self.road = self:rect(283, 439, 514, 180)
    self.dock = self:rect(32, 1726, 1016, 88)
    self.driver = self:rect(44, 1822, 450, 84)
    self.passenger = self:rect(586, 1822, 450, 84)
end

return Layout
