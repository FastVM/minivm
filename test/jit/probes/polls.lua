
local function wait_table()
    local u
    local finish = false
    u = setmetatable({}, {__gc = function () finish = true end})
    local n = 0
    repeat
        u = {}
        n = n + 1
    until finish or n > 5000000
    return n <= 5000000
end

local function wait_closure()
    local u
    local finish = false
    u = setmetatable({}, {__gc = function () finish = true end})
    local n = 0
    repeat
        local i
        u = function () return i end
        n = n + 1
    until finish or n > 5000000
    return n <= 5000000
end

for k = 1, 6 do
    print(k, wait_table(), wait_closure())
end
