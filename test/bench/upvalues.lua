local function counter(start)
    local n = start
    local function inc(by)
        n = n + by
        return n
    end
    local function get()
        return n
    end
    return inc, get
end

local shared = 0
local function bump(k)
    shared = shared + k
end

local incs, gets = {}, {}
for i = 1, 16 do
    incs[i], gets[i] = counter(i)
end
local total = 0
for i = 1, 24000000 do
    local slot = i % 16 + 1
    total = total + incs[slot](i % 3)
    bump(slot)
    if i % 1024 == 0 then
        total = total + gets[slot]()
    end
end
print(total, shared)
