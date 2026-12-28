-- What every weapon of the mechanic shares: its ammunition, which comes back by itself, the time between two shots, and the bodies that it sends through the air.
local haylen = require('haylen')
local m = require('haylen.math')

local config = require('config')

local Weapon = haylen.class('Weapon')

-- What the bodies in the air and the rays touch.
Weapon.targets = {'world', 'props', 'cars', 'robots', 'people'}

function Weapon:init(arsenal, name)
    self.arsenal = arsenal
    self.city = arsenal.city
    self.name = name
    self.values = config.weapons[name]
    self.flights = {}
    self:restart()
end

function Weapon:restart()
    self.ammo = self.values.most
    self.wait = 0
    self.recoil = 0
    self:release()
    for _, flight in ipairs(self.flights) do
        self:removeFlight(flight)
    end
    self.flights = {}
end

-- Adds one hidden instance of a look, which lets the city prepare it before it shows, so the first shot shows it at once.
function Weapon:prepare(look)
    self.city.world:add({mesh = look.mesh, materials = look.materials, castsShadows = false, visible = false})
end

-- The share of the ammunition that is left, from 0 to 1.
function Weapon:share()
    return self.ammo / self.values.most
end

-- The share of the charge of the next shot, from 0 to 1, for a weapon that charges.
function Weapon.charge()
    return 0
end

function Weapon.isCharged()
    return false
end

-- Takes the trigger of this frame, which was pressed in it or is held down, and returns whether a shot left.
function Weapon:pull(dt, pressed, down, muzzle, direction)
    local shoots = pressed and self.recoil <= 0 and self.ammo >= self.values.cost
    if shoots then
        self:spend(self.values.cost)
        self:shoot(muzzle, direction)
    end
    return shoots
end

function Weapon:spend(cost)
    self.ammo = self.ammo - cost
    self.wait = self.values.wait
    self.recoil = self.values.interval
end

-- Lets go of the trigger, such as while the mechanic falls or sits in a car.
function Weapon.release()
end

-- Sends a sphere with a look on its way. The table `flight` holds the look, the speed, the share of gravity, the seconds that it flies at most, and the kind of particles and of size that it leaves behind.
function Weapon:fly(flight, muzzle, direction)
    local city = self.city
    flight.body = city.physics:addBody({
        shape = flight.look.shape,
        position = muzzle + direction * 0.3,
        linearVelocity = direction * flight.speed,
        motionQuality = 'linearCast',
        gravityScale = flight.gravity,
        category = 'bolts',
        mask = Weapon.targets,
    })
    flight.age = 0
    flight.stream = {}
    flight.instance = city.world:add({mesh = flight.look.mesh, materials = flight.look.materials, castsShadows = false})
    flight.body.data = {flight = flight}
    self.flights[#self.flights + 1] = flight
    return flight
end

-- Notes what a body in the air touched. The flight ends in the next frame, outside of the step of the physics.
function Weapon.touch(first, second)
    for own, other in pairs({[first] = second, [second] = first}) do
        local flight = own.data and own.data.flight
        if flight and not flight.touched then
            flight.touched = other
        end
    end
end

function Weapon:removeFlight(flight)
    self.city.world:remove(flight.instance)
    flight.body:destroy()
end

-- Moves the looks with their bodies and ends the flights that touched something or took too long.
function Weapon:updateFlights(dt)
    for index = #self.flights, 1, -1 do
        local flight = self.flights[index]
        flight.age = flight.age + dt
        local place, rotation = flight.body:renderTransform()
        flight.place = place
        self:follow(flight, dt)
        flight.instance.transform = m.compose(place, flight.rotation or rotation, flight.size)
        if flight.touched or flight.age > flight.life then
            table.remove(self.flights, index)
            local touched = flight.touched
            self:removeFlight(flight)
            self:land(flight, touched)
        end
    end
end

-- What a weapon does to a body on its way in every frame.
function Weapon.follow()
end

function Weapon:update(dt)
    self.recoil = math.max(0, self.recoil - dt)
    self.wait = math.max(0, self.wait - dt)
    if self.wait <= 0 then
        self.ammo = math.min(self.values.most, self.ammo + self.values.refill * dt)
    end
    self:updateFlights(dt)
end

return Weapon
