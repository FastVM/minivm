
local M = {}
local function N(x, y) return setmetatable({x = x, y = y}, M) end
M.__add = function(p, q) return N(p.x + q.x, p.y + q.y) end

local function run(a, b, at)
    for k = 1, 200 do
        local c = a + b
        b = c
        if k == at then b.x = '4' end
        local t = setmetatable({x = k, y = k * 1000, z = 1}, M)
        a = t + b
        assert(a.y - b.y == k * 1000)
    end
end

for at = 1, 150 do
    run(N(5, 5), N(5, 5), at)
end

print('ok')
