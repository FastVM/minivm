local function count(...)
    return select("#", ...)
end

local function sum(...)
    local s = 0
    for i = 1, select("#", ...) do
        s = s + select(i, ...)
    end
    return s
end

local function forward(...)
    return sum(...)
end

local function packed(...)
    local t = {...}
    return #t + t[1]
end

local function first(a, ...)
    return a
end

local total = 0
for i = 1, 2000000 do
    total = total + count(i, i, i) + forward(i, 1, 2, 3, 4) + packed(i, 2, 3) + first(i, 5, 6)
    local p = table.pack(i, i + 1)
    total = total + p.n + select(2, table.unpack(p))
end
print(total)
