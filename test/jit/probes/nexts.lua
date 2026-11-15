
local function count(t)
    local n, s = 0, 0
    for k, v in pairs(t) do
        n = n + 1
        if math.type(v) then
            s = s + v
        end
    end
    return n, s
end
for round = 1, 40 do
    count({ 1, 2, 3 })
    count({ a = 1, b = 2 })
    count({ 1, 2, a = 3 })
    count({})
end
print(count({ 1, 2, 3 }))
print(count({ a = 1, b = 2, c = 3 }))
print(count({ 1, 2, nil, 4, x = 5, y = 6 }))
print(count({ [1.5] = 1, [2.5] = 2, [true] = 3, [false] = 4 }))
print(count({ nil, nil, 3 }))
print(count({}))

local function keys_sorted(t)
    local out = {}
    for k in pairs(t) do
        out[#out + 1] = tostring(k)
    end
    table.sort(out)
    return table.concat(out, ",")
end
for round = 1, 40 do
    keys_sorted({ a = 1, b = 2 })
end
print(keys_sorted({ a = 1, b = 2, c = 3, [1] = 1, [2] = 2, [10] = 3, [2.5] = 4 }))

local function clearing()
    local t = {}
    for i = 1, 50 do
        t["k" .. i] = i
        t[i] = i
    end
    local seen = 0
    for k, v in pairs(t) do
        t[k] = nil
        seen = seen + 1
    end
    return seen, next(t)
end
for round = 1, 10 do
    clearing()
end
print(clearing())

local function updating()
    local t = { a = 1, b = 2, c = 3, 10, 20 }
    local s = 0
    for round = 1, 30 do
        for k, v in pairs(t) do
            t[k] = v + 1
            s = s + 1
        end
    end
    return s, t.a, t.b, t.c, t[1], t[2]
end
print(updating())

local function collect_during()
    local t = {}
    for i = 1, 40 do
        t["key" .. i] = { i }
    end
    local n = 0
    for round = 1, 10 do
        for k, v in pairs(t) do
            n = n + v[1]
            if v[1] == 20 then
                collectgarbage()
            end
        end
    end
    return n
end
print(collect_during())

local function direct(t, k)
    local a, b
    for i = 1, 40 do
        a, b = next(t, k)
    end
    return a, b
end
print(direct({ 5 }, nil))
print(direct({ 5 }, 1))
print(direct({ 5, 6 }, 1))
print(direct({ x = 1 }, "x"))
print(direct({ x = 1 }, nil))
print(direct({}, nil))
print((pcall(direct, {}, "missing")))
print((pcall(direct, { 1 }, 5)))
print((pcall(direct, { 1 }, 1.5)))
print((pcall(next, nil)))
print((pcall(next, 5)))

local function hopping()
    local t = { a = 1, b = 2, c = 3, d = 4 }
    local n = 0
    for round = 1, 30 do
        local k = next(t)
        local k2 = next(t, k)
        local k3 = next(t, k)
        if k2 == k3 then
            n = n + 1
        end
    end
    return n
end
print(hopping())

local function two_walks()
    local t = { a = 1, b = 2, c = 3 }
    local n = 0
    for round = 1, 20 do
        for k1 in pairs(t) do
            for k2 in pairs(t) do
                n = n + 1
            end
        end
    end
    return n
end
print(two_walks())

local function meta_pairs()
    local t = setmetatable({}, { __pairs = function(self)
        return function(_, k)
            if not k then
                return 1, "one"
            end
        end, self, nil
    end })
    local out
    for round = 1, 30 do
        for k, v in pairs(t) do
            out = v
        end
    end
    return out
end
print(meta_pairs())

local function with_meta()
    local t = setmetatable({ a = 1 }, { __index = { b = 2 } })
    local n = 0
    for round = 1, 30 do
        for k, v in pairs(t) do
            n = n + v
        end
    end
    return n
end
print(with_meta())

local function kinds_mix()
    local t = { 1, "two", 3.5, true, {}, print, x = 1, y = "s", z = 2.5 }
    local out = {}
    for round = 1, 30 do
        local i = 0
        for k, v in pairs(t) do
            i = i + 1
            out[i] = type(k) .. ":" .. type(v)
        end
    end
    table.sort(out)
    return table.concat(out, " ")
end
print(kinds_mix())

local function stateful_next()
    local n = 0
    local nx = next
    local t = { 1, 2, 3 }
    for round = 1, 60 do
        if round == 40 then
            nx = function(s, k)
                if not k then
                    return 1, 100
                end
            end
        end
        for k, v in nx, t do
            n = n + v
        end
    end
    return n
end
print(stateful_next())

local function three_vals()
    local n = 0
    for round = 1, 40 do
        local a, b, c = next({ 7 })
        n = n + a + b + (c or 0)
        local d = next({ 7 })
        n = n + d
    end
    return n
end
print(three_vals())

local function grow_array()
    local t = { 1, 2, 3 }
    local n = 0
    for round = 1, 30 do
        for i, v in pairs(t) do
            n = n + v
        end
        t[#t + 1] = round
    end
    return n
end
print(grow_array())

local function shrink_hash()
    local t = {}
    for i = 1, 20 do
        t["k" .. i] = i
    end
    local n = 0
    for i = 1, 20 do
        t["k" .. i] = nil
        for k, v in pairs(t) do
            n = n + v
        end
    end
    return n
end
print(shrink_hash())

local function many_live(t)
    local a, b, c, d, e, f, g = 0, 0, 0, 0, 0, 0, 0
    for k, v in pairs(t) do
        a = a + 1
        b = b + 2
        c = c + 3
        d = d + 4
        e = e + 5
        f = f + 6
        g = g + 7
        if type(v) == "number" then
            g = g + v
        end
    end
    return a, b, c, d, e, f, g
end
local mixed = { x = 1, y = 2, z = 3 }
for round = 1, 60 do
    if round == 30 then
        mixed.y = "s"
    elseif round == 45 then
        mixed.y = 2.5
        mixed.z = true
    end
    many_live(mixed)
end
print(many_live(mixed))
print(many_live({ p = "a", q = 1.5, r = {} }))

local function iters(t)
    local f, s, c = pairs(t)
    local g, u, d = ipairs(t)
    local n = 0
    for k, v in pairs(t) do
        n = n + 1
    end
    for i, v in ipairs(t) do
        n = n + 10
    end
    return n, f == next, s == t, c, g == u, u == t, d
end
local plain = { 1, 2, x = 3 }
for round = 1, 40 do
    iters(plain)
end
print(iters(plain))
local custom = setmetatable({ 5 }, { __pairs = function(t)
    return function(_, k)
        if k == nil then
            return "only", 1
        end
    end, t, nil
end })
for round = 1, 30 do
    iters(custom)
end
print(iters(custom))
local proxy = setmetatable({}, { __index = function(_, i)
    if i <= 3 then
        return i * 2
    end
end })
print(iters(proxy))
print(pcall(iters, nil))

local function fresh_reads(q)
    local r = 0
    for i = 1, 40 do
        local p = { i, i * 2, i * 3 }
        r = r + p[1] + p[2] + p[3] + p[1]
        local alias = p
        p = q
        r = r + p[1] + alias[2] + #alias
        p = { 5 }
        r = r + p[1] + (p[2] or 0)
    end
    return r
end
local proxy_q = setmetatable({}, { __index = function(_, k) return 1000 * k end })
print(fresh_reads({ 7, 8 }), fresh_reads(proxy_q))

local function isum(t)
    local s = 0
    for i, v in ipairs(t) do
        s = s + i * v
    end
    return s
end
local plain_mt = setmetatable({ 1, 2, 3 }, { __tostring = function() return "x" end })
local index_mt = setmetatable({ 1, 2 }, { __index = function(_, k) if k <= 5 then return k * 10 end end })
local later = setmetatable({ 4, 5 }, {})
local sums = {}
for round = 1, 40 do
    if round == 30 then
        getmetatable(later).__index = function(_, k) if k == 3 then return 100 end end
    end
    sums[#sums + 1] = isum(plain_mt) + isum(index_mt) + isum(later)
end
print(sums[1], sums[29], sums[30], sums[40])

local function walk(v, acc)
    if type(v) ~= "table" then
        acc[#acc + 1] = tostring(v)
        return
    end
    if rawget(v, 1) ~= nil or next(v) == nil then
        local n = 0
        for _, x in ipairs(v) do
            n = n + 1
            walk(x, acc)
        end
        acc[#acc + 1] = "#" .. n
    else
        local keys = {}
        for k, x in pairs(v) do
            keys[#keys + 1] = k
        end
        table.sort(keys)
        for _, k in ipairs(keys) do
            acc[#acc + 1] = k
            walk(v[k], acc)
        end
    end
end
local docs = {}
for i = 1, 30 do
    docs[i] = {id = i, name = "n" .. i, tags = {"a", i, 2.5, true}, on = i % 2 == 0, inner = {x = i, deep = {i}}}
end
local hashed = {1, 2, 3}
hashed[5] = 5
docs[#docs + 1] = hashed
local spare = {}
spare[3] = 3
spare[1] = 1
spare[2] = 2
docs[#docs + 1] = spare
docs[#docs + 1] = {}
for _ = 1, 5 do
    walk(docs, {})
end
local acc = {}
walk(docs, acc)
print(#acc, table.concat(acc, " ", 1, 40), table.concat(acc, " ", #acc - 20))
