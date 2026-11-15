
local function first3(...)
    local a, b, c = ...
    return a, b, c, select("#", ...)
end
local function pass(...)
    return first3(...)
end
local function run(f)
    local out = {}
    for i = 1, 40 do
        local a, b, c, n = f(i)
        out[#out + 1] = tostring(a) .. "," .. tostring(b) .. "," .. tostring(c) .. "," .. n
    end
    return out[1] .. " " .. out[40]
end
print(run(function(i) return pass() end))
print(run(function(i) return pass(i) end))
print(run(function(i) return pass(i, nil) end))
print(run(function(i) return pass(nil, i) end))
print(run(function(i) return pass(i, i + 1, i + 2) end))
print(run(function(i) return pass(i, nil, nil) end))
print(run(function(i) return pass(i, 2, 3, 4, 5) end))
print(run(function(i) return pass(i % 3 == 0 and nil or i, "x") end))

local function named(...t)
    return #t, t.n, t[1]
end
for i = 1, 40 do
    named(i, i)
end
print(named(1, 2))
print(named())
print(named(1, nil))

local function count(...)
    local s = 0
    for i = 1, select("#", ...) do
        local v = select(i, ...)
        if v ~= nil then
            s = s + v
        end
    end
    return s
end
local function sizes()
    local s = 0
    for i = 1, 60 do
        local k = i % 5
        if k == 0 then
            s = s + count()
        elseif k == 1 then
            s = s + count(i)
        elseif k == 2 then
            s = s + count(i, nil)
        elseif k == 3 then
            s = s + count(i, i, i)
        else
            s = s + count(i, i, i, i)
        end
    end
    return s
end
print(sizes())

local acc = 0
for i = 1, 3000 do
    local a, b = pass({ v = i }, "s" .. i)
    acc = acc + a.v + #b
end
print(acc)
