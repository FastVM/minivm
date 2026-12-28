local function sort(keys, spare, n)
    local count = {}
    for shift = 0, 24, 8 do
        for b = 1, 256 do
            count[b] = 0
        end
        for i = 1, n do
            local b = (keys[i] >> shift & 0xff) + 1
            count[b] = count[b] + 1
        end
        local at = 1
        for b = 1, 256 do
            local size = count[b]
            count[b] = at
            at = at + size
        end
        for i = 1, n do
            local key = keys[i]
            local b = (key >> shift & 0xff) + 1
            local to = count[b]
            count[b] = to + 1
            spare[to] = key
        end
        keys, spare = spare, keys
    end
end

local n = 1000000
local keys, spare = {}, {}
for i = 1, n do
    keys[i] = 0
    spare[i] = 0
end
local x = 12345
local sum, drops = 0, 0
for _ = 1, 20 do
    for i = 1, n do
        x = x * 16807 % 2147483647
        keys[i] = x
    end
    sort(keys, spare, n)
    local last = 0
    for i = 1, n do
        local key = keys[i]
        if key < last then
            drops = drops + 1
        end
        sum = (sum * 31 + key) & 0xffffffff
        last = key
    end
end
print(sum, drops)
