local function vec(x, y, z)
    return {x = x, y = y, z = z}
end

local function add(a, b)
    return vec(a.x + b.x, a.y + b.y, a.z + b.z)
end

local function sub(a, b)
    return vec(a.x - b.x, a.y - b.y, a.z - b.z)
end

local function scale(a, k)
    return vec(a.x * k, a.y * k, a.z * k)
end

local function dot(a, b)
    return a.x * b.x + a.y * b.y + a.z * b.z
end

local function unit(a)
    return scale(a, 1.0 / math.sqrt(dot(a, a)))
end

local function hit(sphere, from, dir)
    local to = sub(sphere.center, from)
    local along = dot(to, dir)
    local gap = sphere.radius * sphere.radius - (dot(to, to) - along * along)
    if gap < 0.0 then
        return nil
    end
    local half = math.sqrt(gap)
    if along - half > 0.001 then
        return along - half
    elseif along + half > 0.001 then
        return along + half
    else
        return nil
    end
end

local function nearest(spheres, from, dir)
    local best, found = math.huge, nil
    for i = 1, #spheres do
        local t = hit(spheres[i], from, dir)
        if t and t < best then
            best, found = t, spheres[i]
        end
    end
    return found, best
end

local sun = unit(vec(1.0, 2.0, -1.5))

local function trace(spheres, from, dir, depth)
    local sphere, t = nearest(spheres, from, dir)
    if not sphere then
        local k = 0.5 * (dir.y + 1.0)
        return vec(1.0 - 0.5 * k, 1.0 - 0.3 * k, 1.0)
    end
    local at = add(from, scale(dir, t))
    local normal = unit(sub(at, sphere.center))
    local light = dot(normal, sun)
    if light < 0.1 or nearest(spheres, at, sun) then
        light = 0.1
    end
    local color = scale(sphere.color, light)
    if depth > 0 and sphere.shine > 0.0 then
        local out = sub(dir, scale(normal, 2.0 * dot(dir, normal)))
        color = add(scale(color, 1.0 - sphere.shine), scale(trace(spheres, at, out, depth - 1), sphere.shine))
    end
    return color
end

local x = 12345
local function rand()
    x = x * 16807 % 2147483647
    return x / 2147483647.0
end

local spheres = {}
for i = 0, 8 do
    spheres[i + 1] = {
        center = vec((i % 3 - 1) * 2.5, (i // 3 - 1) * 2.0, 6.0 + i * 0.7),
        radius = 0.8 + rand() * 0.6,
        color = vec(rand(), rand(), rand()),
        shine = (i % 3) * 0.35,
    }
end

local width, height = 640, 480
local eye = vec(0.0, 0.0, -4.0)
local total = vec(0.0, 0.0, 0.0)
for row = 0, height - 1 do
    for col = 0, width - 1 do
        local dir = unit(vec((col - width / 2) / height, (height / 2 - row) / height, 1.0))
        total = add(total, trace(spheres, eye, dir, 4))
    end
end
print(string.format("%.4f %.4f %.4f", total.x, total.y, total.z))
