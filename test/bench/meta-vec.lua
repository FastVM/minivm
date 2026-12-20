local Vec = {}
Vec.__index = Vec

local function vec(x, y)
    return setmetatable({x = x, y = y}, Vec)
end

Vec.__add = function(a, b)
    return vec(a.x + b.x, a.y + b.y)
end
Vec.__sub = function(a, b)
    return vec(a.x - b.x, a.y - b.y)
end
Vec.__mul = function(a, k)
    return vec(a.x * k, a.y * k)
end

local function simulate(n, pos, vel, gravity)
    local sum = 0
    for i = 1, n do
        vel = vel + gravity * 0.01
        pos = pos + vel * 0.01
        if pos.y < 0 then
            pos = pos - vel * 0.02
            vel = vel * -0.5
        end
        sum = sum + pos.x
    end
    return sum, pos, vel
end

local sum, pos = simulate(3000000, vec(0, 10), vec(1, 0), vec(0, -9.8))
print(string.format("%.6f %.6f %.6f", sum, pos.x, pos.y))
