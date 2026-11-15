
local function same(a, b)
    local n = 0
    for i = 1, 40 do
        if a == b then
            n = n + 1
        end
        if a ~= b then
            n = n + 100
        end
    end
    return n
end

local plain1, plain2 = {}, {}
local tagged = setmetatable({}, { __tostring = function() return "tag" end })
local eq_meta = { __eq = function(x, y) return true end }
local eq1 = setmetatable({}, eq_meta)
local eq2 = setmetatable({}, eq_meta)
local other_eq = setmetatable({}, { __eq = function(x, y) return false end })
local cases = {
    { plain1, plain1 }, { plain1, plain2 }, { plain1, tagged }, { tagged, plain1 }, { tagged, tagged },
    { eq1, eq2 }, { eq1, plain1 }, { plain1, eq1 }, { eq1, other_eq }, { other_eq, eq1 }, { eq1, eq1 },
}
for round = 1, 3 do
    for i = 1, #cases do
        same(cases[i][1], cases[i][2])
    end
end
for i = 1, #cases do
    print(i, same(cases[i][1], cases[i][2]))
end

local late = setmetatable({}, {})
local function check_late(round)
    if round == 30 then
        getmetatable(late).__eq = function() return true end
    end
    return late == plain1
end
local seen = {}
for round = 1, 40 do
    seen[#seen + 1] = tostring(check_late(round))
end
print(table.concat(seen, " "))

local function find(list, x)
    for i = 1, #list do
        if list[i] == x then
            return i
        end
    end
    return 0
end
local list = {}
for i = 1, 20 do
    list[i] = {}
end
local total = 0
for round = 1, 30 do
    for i = 1, 20, 3 do
        total = total + find(list, list[i])
    end
    total = total + find(list, plain1)
end
print(total)

local calls = 0
local counted = { __eq = function(x, y)
    calls = calls + 1
    return rawequal(x, y)
end }
local c1, c2 = setmetatable({}, counted), setmetatable({}, counted)
local hits = 0
for i = 1, 40 do
    if c1 == c2 then
        hits = hits + 1
    end
    if c1 == c1 then
        hits = hits + 1
    end
end
print(hits, calls)
