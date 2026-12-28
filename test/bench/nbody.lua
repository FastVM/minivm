local sqrt = math.sqrt

local function advance(bodies, n, dt)
    for i = 1, n do
        local a = bodies[i]
        local ax, ay, az, am = a.x, a.y, a.z, a.mass
        local vx, vy, vz = a.vx, a.vy, a.vz
        for j = i + 1, n do
            local b = bodies[j]
            local dx, dy, dz = ax - b.x, ay - b.y, az - b.z
            local d2 = dx * dx + dy * dy + dz * dz + 0.01
            local mag = dt / (d2 * sqrt(d2))
            local bm = b.mass * mag
            vx = vx - dx * bm
            vy = vy - dy * bm
            vz = vz - dz * bm
            bm = am * mag
            b.vx = b.vx + dx * bm
            b.vy = b.vy + dy * bm
            b.vz = b.vz + dz * bm
        end
        a.vx = vx
        a.vy = vy
        a.vz = vz
        a.x = ax + dt * vx
        a.y = ay + dt * vy
        a.z = az + dt * vz
    end
end

local function energy(bodies, n)
    local e = 0.0
    for i = 1, n do
        local a = bodies[i]
        e = e + 0.5 * a.mass * (a.vx * a.vx + a.vy * a.vy + a.vz * a.vz)
        for j = i + 1, n do
            local b = bodies[j]
            local dx, dy, dz = a.x - b.x, a.y - b.y, a.z - b.z
            e = e - a.mass * b.mass / sqrt(dx * dx + dy * dy + dz * dz + 0.01)
        end
    end
    return e
end

local x = 12345
local function rand()
    x = x * 16807 % 2147483647
    return x / 2147483647
end

local n = 5
local bodies = {}
for i = 1, n do
    bodies[i] = {
        x = rand() * 10.0 - 5.0,
        y = rand() * 10.0 - 5.0,
        z = rand() * 10.0 - 5.0,
        vx = rand() - 0.5,
        vy = rand() - 0.5,
        vz = rand() - 0.5,
        mass = rand() + 0.1,
    }
end
print(string.format("%.6f", energy(bodies, n)))
for _ = 1, 4000000 do
    advance(bodies, n, 0.001)
end
print(string.format("%.6f", energy(bodies, n)))
