-- The tuning values that the systems of the game share, in meters, seconds and radians. The map itself comes from `content/data/city.json`, which `tools/write-city.py` writes.
return {
    -- The districts in the order of the story, each with the task of its citizen before the relay can be repaired.
    districts = {
        {name = 'old-town', task = 'delivery'},
        {name = 'harbor', task = 'clear'},
        {name = 'downtown', task = 'chase'},
        {name = 'park', task = 'storm'},
    },

    -- How near a district loads, and how far beyond that it stays.
    streaming = {load = 90, margin = 40},

    -- Where the first game starts: before the kiosk of the old town, with the van half on the sidewalk, out of the way of the traffic.
    start = {x = -146.5, z = -136.5, angle = 2.7},
    van = {x = -155.3, z = -130, angle = 0},

    -- The other cars that wait to be borrowed, along their lanes and half on the sidewalk like the van.
    parked = {
        {kind = 'compact', x = -84.7, z = -116, angle = math.pi},
        {kind = 'compact', x = 84.7, z = -116, angle = 0},
        {kind = 'truck', x = -155.1, z = 103, angle = 0},
        {kind = 'compact', x = 84.7, z = 128, angle = 0},
    },

    clock = {day = 720, start = 9.5},

    player = {
        hearts = 5, walk = 2.4, run = 4.8, sprint = 7.4, aimSpeed = 2.6, swimSpeed = 2.4, jump = 5.4, mercy = 2.2, rest = 11, swimDepth = 0.95, reach = 2.6, limit = 352,
        faint = 3,
    },

    -- How far the view looks for a target, and the angle within which it helps to aim.
    aim = {range = 60, assist = 0.16},

    -- The weapons. Each holds `most` shots or units of cold, spends `cost` of them with a shot or `drain` of them in a second, waits `wait` seconds after the last one and gains `refill` in a second, with `interval` seconds between two shots.
    weapons = {
        bolt = {most = 10, refill = 2.4, wait = 0.45, interval = 0.2, cost = 1, range = 60, damage = 1, noise = 34, charge = 0.6, chargeCost = 4, chargeSpeed = 34},
        bubble = {most = 5, refill = 0.6, wait = 0.9, interval = 0.4, cost = 1, speed = 17, life = 2.6, hold = 6, noise = 12},
        frost = {most = 100, refill = 24, wait = 0.8, interval = 0, drain = 26, reach = 9, angle = 0.3, freeze = 0.9, hold = 5, noise = 14},
        rocket = {most = 3, refill = 0.16, wait = 1.5, interval = 0.7, cost = 1, speed = 24, life = 2.8, reach = 45, damage = 6, noise = 40},
    },

    -- A burst of a charged bolt or a rocket: how far it reaches in meters, what it does to a robot in its middle, how hard it throws and how far it is heard.
    burst = {radius = 4.6, damage = 4, impulse = 420, noise = 48},

    robots = {
        most = 9, near = 34, far = 95, gone = 150, forget = 6, respawn = 70,
        kinds = {
            sweeper = {health = 3, speed = 2.1, chase = 3.6, radius = 0.55, height = 1.1, reach = 1.5, throw = 5.5, windUp = 1, recover = 1.4, sight = 20, model = 'models/robots/sweeper.glb'},
            lifter = {health = 6, speed = 1.7, chase = 3.4, radius = 0.75, height = 2, reach = 2.1, throw = 9, windUp = 1.6, recover = 2.4, sight = 24, model = 'models/robots/lifter.glb'},
            courier = {health = 2, speed = 2.6, chase = 4.6, radius = 0.45, height = 1, reach = 1.3, throw = 4.5, windUp = 0.7, recover = 1.2, sight = 22, coward = true, model = 'models/robots/courier.glb'},
        },
    },

    people = {rich = 26, plain = 14, near = 30, gone = 105, walk = 1.35, flee = 4.4, models = {'baker', 'gardener', 'sailor', 'student'}},
    traffic = {rich = 14, plain = 8, near = 55, gone = 170, speed = 8.5, turnSpeed = 4.5, gap = 5, sight = 13},
    signals = {go = 9, slow = 2, clear = 1.4},

    -- The cars that a person drives. The share `rear` of the engine drives the rear wheels, and the share `traction` holds the power back before the tires break away: the van and the truck drive all four wheels and keep their line under full gas, while the small car drives its rear wheels alone and slides its tail a little in a hard corner. The box of the chassis has its middle `lift` meters over the ground, and the seat is where the hips of the driver go.
    cars = {
        van = {mass = 1500, torque = 400, rear = 0.6, brake = {front = 1100, rear = 500}, traction = 1, size = {1.8, 1.45, 4}, lift = 1.3, seat = {-0.42, 0.95, -0.75}, steer = 0.56, model = 'models/cars/van.glb'},
        compact = {mass = 1000, torque = 320, rear = 1, brake = {front = 640, rear = 220}, traction = 0.2, size = {1.56, 1.05, 3}, lift = 0.95, seat = {-0.34, 0.6, 0.1}, steer = 0.6, model = 'models/cars/compact.glb'},
        truck = {mass = 2600, torque = 760, rear = 0.6, brake = {front = 2200, rear = 1000}, traction = 1, size = {2.3, 2, 6}, lift = 1.6, seat = {-0.46, 1.25, -1.6}, steer = 0.52, model = 'models/cars/truck.glb'},
    },

    -- The tasks: the seconds and the stops of the delivery, the robots to beat at once and in all, the hits that stop the stolen truck and the seconds that a repair takes.
    tasks = {
        delivery = {seconds = 110, reach = 11, stops = {{-74, -153}, {-86, -86}, {-166, -88}, {-154, -153}}},
        clear = {robots = {'sweeper', 'courier', 'sweeper', 'lifter', 'sweeper', 'courier'}, together = 2, pause = 2.5},
        chase = {seconds = 170, hits = 3, speed = 11, near = 17},
        storm = {robots = {'sweeper', 'courier', 'sweeper', 'lifter', 'sweeper', 'courier', 'lifter', 'sweeper'}, together = 2, pause = 1},
        repair = 5,
        reach = 3.4,
    },

    -- Low waves, so the quay and the beach stay dry.
    sea = -1.2,
    waves = {
        {direction = {1, 0.35}, wavelength = 17, amplitude = 0.1, steepness = 0.35},
        {direction = {-0.5, 1}, wavelength = 8.5, amplitude = 0.06, steepness = 0.4},
        {direction = {0.8, -0.7}, wavelength = 4.2, amplitude = 0.03, steepness = 0.4},
    },
}
