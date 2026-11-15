
local function build(keys)
    local t = {}
    for i = 1, #keys do
        t[keys[i]] = i
    end
    return t
end
local names = {}
for i = 1, 100 do
    names[i] = "key" .. i
end
for round = 1, 30 do
    build(names)
end
local t = build(names)
local s = 0
for i = 1, #names do
    s = s + t[names[i]]
end
print(s, t.key1, t.key100, t.key101)

local function fields(n)
    local o = {}
    o.a = n
    o.b = n + 1
    o.c = tostring(n)
    o.d = { n }
    return o
end
local function shapes()
    local total = 0
    for i = 1, 60 do
        local o
        if i % 3 == 0 then
            o = { z = 1 }
        elseif i % 3 == 1 then
            o = { y = 1, x = 2, w = 3, v = 4 }
        else
            o = {}
        end
        o.a = i
        o.b = i * 2
        o.name = "n" .. i
        total = total + o.a + o.b + #o.name
    end
    return total
end
for round = 1, 10 do
    fields(round)
end
local f = fields(5)
print(f.a, f.b, f.c, f.d[1], shapes())

local function into_meta()
    local log = {}
    local mt = { __newindex = function(self, k, v)
        log[#log + 1] = k
        rawset(self, k, v)
    end }
    local keys = { "p", "q", "r" }
    for round = 1, 30 do
        local o = setmetatable({}, mt)
        for i = 1, #keys do
            o[keys[i]] = round
        end
        o.extra = round
    end
    return #log
end
print(into_meta())

local function grow()
    local t = {}
    for i = 1, 500 do
        t["g" .. (i % 97)] = i
        t["h" .. i] = i
    end
    local n = 0
    for k, v in pairs(t) do
        n = n + 1
    end
    return n, t.g1, t.h500
end
print(grow())

local function old_target()
    local keep = {}
    collectgarbage()
    collectgarbage()
    for i = 1, 300 do
        keep["k" .. i] = { i }
        if i % 100 == 0 then
            collectgarbage("step")
        end
    end
    collectgarbage()
    local s = 0
    for i = 1, 300 do
        s = s + keep["k" .. i][1]
    end
    return s
end
print(old_target())

local function delete_reinsert()
    local t = {}
    local k = "dk"
    local n = 0
    for i = 1, 60 do
        t[k] = i
        t[k] = nil
        t[k] = i * 2
        n = n + t[k]
        t[k] = nil
    end
    return n, t[k], next(t)
end
print(delete_reinsert())

local function long_keys()
    local t = {}
    for i = 1, 40 do
        local k = string.rep("L", 40) .. i
        t[k] = i
    end
    local s = 0
    for i = 1, 40 do
        s = s + t[string.rep("L", 40) .. i]
    end
    return s
end
print(long_keys())

local function rope_keys()
    local base = string.rep("r", 300)
    local t = {}
    for i = 1, 30 do
        t[base .. i] = i
    end
    return t[base .. "7"], t[base .. "30"]
end
print(rope_keys())

local function weak_insert()
    local t = setmetatable({}, { __mode = "v" })
    for i = 1, 40 do
        t["w" .. i] = "value" .. i
    end
    return t.w1 ~= nil
end
print(weak_insert())

local function proxy_insert()
    local store = {}
    local p = setmetatable({}, { __index = store, __newindex = store })
    for i = 1, 40 do
        p["s" .. (i % 5)] = i
    end
    return rawget(p, "s1"), store.s1, p.s0
end
print(proxy_insert())

local function literal_index()
    local out = {}
    for i = 1, 40 do
        local t = {}
        t[1] = i
        t[2] = "two"
        t[3] = 3.5
        t[4] = { i }
        t[6] = "gap"
        t[5] = 5
        out[i] = #t .. ":" .. t[1] .. t[2] .. t[3] .. t[4][1] .. t[5] .. t[6]
    end
    local h = {}
    h[2] = "b"
    h[1] = "a"
    return out[40], #h, h[1], h[2]
end
print(literal_index())

local function literal_index_meta()
    local log = 0
    local t = setmetatable({}, { __newindex = function(self, k, v)
        log = log + 1
        rawset(self, k, v)
    end })
    for i = 1, 3 do
        t[1] = i
        t[2] = i
    end
    return log, t[1], t[2]
end
print(literal_index_meta())

local function nil_stores()
    local t = { a = 1, b = 2, c = 3 }
    local k = "b"
    local n = 0
    for i = 1, 60 do
        t.a = nil
        t[k] = nil
        t.a = i
        t[k] = i
        n = n + t.a + t[k]
    end
    t.zz = nil
    return n, t.a, t.b, t.c, t.zz
end
print(nil_stores())

local function nil_store_meta()
    local log = {}
    local t = setmetatable({ x = 1 }, { __newindex = function(self, k, v)
        log[#log + 1] = k
    end })
    for i = 1, 40 do
        t.x = nil
        t.x = nil
        rawset(t, "x", i)
    end
    return #log, t.x
end
print(nil_store_meta())

local function ref_store()
    local stack = {}
    local objs = {}
    for i = 1, 20 do
        objs[i] = {}
    end
    local depth = 0
    for round = 1, 40 do
        for i = 1, #objs do
            local o = objs[i]
            stack[o] = true
            depth = depth + (stack[o] and 1 or 0)
            stack[o] = nil
            depth = depth + (stack[o] and 1 or 0)
        end
    end
    local f = function() end
    stack[f] = 1
    for i = 1, 40 do
        stack[f] = stack[f] + 1
    end
    return depth, stack[f], next(stack) == f
end
print(ref_store())

local function count_words(text)
    local counts = {}
    for w in text:gmatch("%a+") do
        counts[w] = (counts[w] or 0) + 1
    end
    local keys = {}
    for k in pairs(counts) do
        keys[#keys + 1] = k .. "=" .. counts[k]
    end
    table.sort(keys)
    return table.concat(keys, " ")
end
for round = 1, 20 do
    count_words("a b a c b a")
end
print(count_words("the cat and the dog and the bird"))

local function old_fresh_keys()
    local t = {}
    collectgarbage()
    collectgarbage()
    for i = 1, 2000 do
        local k = "fk" .. i
        t[k] = { i }
        if i % 500 == 0 then
            collectgarbage("step")
        end
    end
    collectgarbage()
    local s = 0
    for i = 1, 2000 do
        s = s + t["fk" .. i][1]
    end
    for i = 1, 2000, 2 do
        t["fk" .. i] = nil
    end
    local n = 0
    for k, v in pairs(t) do
        n = n + 1
    end
    return s, n
end
print(old_fresh_keys())

local function class_fields()
    local Point = {}
    Point.__index = Point
    function Point.len(p)
        return p.x + p.y
    end
    local log = 0
    local total = 0
    for i = 1, 80 do
        local p = setmetatable({}, Point)
        p.x = i
        p.y = i * 2
        p["n" .. (i % 7)] = i
        total = total + p:len()
        if i == 40 then
            Point.__newindex = function(self, k, v)
                log = log + 1
                rawset(self, k, v)
            end
        end
    end
    local q = setmetatable({}, { __newindex = {} })
    for i = 1, 30 do
        q.z = i
    end
    return total, log, rawget(q, "z"), getmetatable(q).__newindex.z
end
print(class_fields())
