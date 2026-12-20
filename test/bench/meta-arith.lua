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
Vec.__eq = function(a, b)
    return a.x == b.x and a.y == b.y
end
Vec.__lt = function(a, b)
    return a.x < b.x
end
Vec.__len = function(a)
    return a.x + a.y
end
Vec.__unm = function(a)
    return vec(-a.x, -a.y)
end

local lazy = setmetatable({}, {__index = function(_, k)
    return k * 2
end})
local sink = setmetatable({}, {__newindex = function(t, k, v)
    rawset(t, k, v + 1)
end})

local acc = vec(0, 0)
local step = vec(1, 2)
local total = 0
for i = 1, 1500000 do
    acc = acc + step * (i % 3) - step
    if acc == step then
        total = total + 1
    end
    if acc < step then
        total = total + #acc
    end
    if i % 4 == 0 then
        acc = -acc
    end
    total = total + lazy[i % 50]
    sink[i % 64 + 1000000 + i] = i
end
print(total, acc.x, acc.y)
