local function show(...)
    local parts = {}
    for i = 1, select("#", ...) do
        parts[i] = tostring(select(i, ...))
    end
    print(table.concat(parts, " "))
end

local step = function(x) return x + 1 end
local function loop_step(n)
    local s = 0
    for i = 1, n do
        s = step(s) + i % 3
    end
    return s
end
show(loop_step(300))
step = function(x) return x * 2 % 1000 end
show(loop_step(300))
step = function(x) return x - 1 end
show(loop_step(300))

local swap = function(x) return x + 1 end
local function loop_swap_inside(n)
    local s = 0
    for i = 1, n do
        s = swap(s)
        if i == n // 2 then
            swap = function(x) return x + 10 end
        end
    end
    return s
end
show(loop_swap_inside(400))
show(loop_swap_inside(400))

local target = function(x) return x + 1 end
local function changer(i)
    if i % 50 == 0 then
        target = function(x) return x + i end
    end
end
local function loop_changer(n)
    local s = 0
    for i = 1, n do
        s = target(s)
        changer(i)
    end
    return s
end
show(loop_changer(500))

local count = 0
local function loop_counter(n)
    for i = 1, n do
        count = count + i
    end
    return count
end
show(loop_counter(300))
count = 0.5
show(loop_counter(300))
count = 7
show(loop_counter(300))

local value = 10
local function reader(n)
    local s = 0
    for i = 1, n do
        s = s + value
    end
    return s
end
show(reader(300))
value = 2.5
show(reader(300))
value = "3"
show(reader(300))
value = 4
show(reader(300))

local kinds = 1
local function flip_reader(n)
    local s = 0
    for i = 1, n do
        local v = kinds
        if type(v) == "number" then
            s = s + v
        else
            s = s + #v
        end
    end
    return s
end
for round = 1, 600 do
    if round % 2 == 0 then
        kinds = "ab"
    else
        kinds = round
    end
    flip_reader(20)
end
show(flip_reader(20), kinds)

local hidden = function(x) return x + 1 end
local function set_by_debug(n)
    local s = 0
    for i = 1, n do
        s = hidden(s)
        if i == n // 2 then
            local self = debug.getinfo(1, "f").func
            for u = 1, 20 do
                local name = debug.getupvalue(self, u)
                if name == "hidden" then
                    debug.setupvalue(self, u, function(x) return x + 100 end)
                elseif name == nil then
                    break
                end
            end
        end
    end
    return s
end
show(set_by_debug(300))

local shared = 0
local co = coroutine.wrap(function()
    while true do
        shared = shared + 1000
        coroutine.yield()
    end
end)
local function loop_coro(n)
    local s = 0
    for i = 1, n do
        s = s + shared
        if i % 100 == 0 then co() end
    end
    return s
end
show(loop_coro(1000))

local function make_counter()
    local c = 0
    local function bump(by) c = c + by; return c end
    local function peek() return c end
    return bump, peek
end
local bump, peek = make_counter()
local function loop_open(n)
    local s = 0
    for i = 1, n do
        s = s + peek()
        if i % 7 == 0 then bump(i) end
    end
    return s
end
show(loop_open(500))

local function outer_owner(n)
    local x = 1
    local function get() return x end
    local s = 0
    for i = 1, n do
        x = i
        s = s + get()
    end
    return s
end
show(outer_owner(500))

local cfg = {scale = 2, offset = 1}
local function scaled(n)
    local s = 0
    for i = 1, n do
        s = s + i * cfg.scale + cfg.offset
    end
    return s
end
show(scaled(300))
cfg = {offset = 3, scale = 5}
show(scaled(300))
cfg = setmetatable({}, {__index = {scale = 7, offset = 0}})
show(scaled(300))
cfg = {scale = 1.5, offset = 0.25}
show(scaled(300))

local function grow_inside(t, n)
    local s = 0
    for i = 1, n do
        s = s + t.a
        t["k" .. i] = i
        s = s + t.a
    end
    return s
end
show(grow_inside({a = 1}, 300))
show(grow_inside({a = 2, b = 3, c = 4}, 300))

local function empty_then_filled(t, n)
    local s = 0
    for i = 1, n do
        local v = t.x
        if v then s = s + v end
        if i == n // 3 then t.x = 5 end
        if i == 2 * n // 3 then t.y = 6; t.z = 7; t.w = 8 end
    end
    return s
end
for _ = 1, 30 do empty_then_filled({}, 30) end
show(empty_then_filled({}, 300))
show(empty_then_filled({x = 1}, 300))

local function small_then_big(t, n)
    local s = 0
    for i = 1, n do
        s = s + t.v
    end
    return s
end
local small = {v = 1}
for _ = 1, 30 do small_then_big(small, 30) end
local big = {}
for i = 1, 200 do big["f" .. i] = i end
big.v = 3
show(small_then_big(big, 300))
local tiny = {}
tiny.v = 9
show(small_then_big(tiny, 300))

local function meta_midway(t, n)
    local s = 0
    for i = 1, n do
        s = s + (t.v or 0)
        if i == n // 2 then
            setmetatable(t, {__index = function() return 100 end})
            t.v = nil
        end
    end
    return s
end
show(meta_midway({v = 1}, 300))

local function alias_store(a, b, n)
    local s = 0
    for i = 1, n do
        local v = a.f
        if v == nil then
            s = s + 100
            v = 0
        else
            s = s + v
        end
        if i % 10 == 0 then b.f = nil end
        a.f = v + 1
    end
    return s, a.f
end
local shared_t = {f = 1, g = 2}
show(alias_store(shared_t, shared_t, 60))
local watched = setmetatable({f = 1}, {__newindex = function(t, k, v) rawset(t, k, v * 10) end})
show(alias_store(watched, watched, 60))
show(alias_store({f = 1}, {f = 1}, 60))

local function alias_grow(a, b, n)
    local s = 0
    for i = 1, n do
        s = s + a.f
        b["k" .. i] = i
        a.f = a.f + 1
    end
    return s, a.f
end
local grown = {f = 1}
show(alias_grow(grown, grown, 100))

local function alias_kind(a, b, n)
    local s = 0
    for i = 1, n do
        local v = a.f
        if type(v) == "number" then s = s + v else s = s + #v end
        if i % 7 == 0 then b.f = "seven" end
        a.f = i
    end
    return s
end
local kinded = {f = 0}
show(alias_kind(kinded, kinded, 70))

local Cls = {}
Cls.__index = Cls
Cls.count = 0
local function bump_all(list, n)
    for r = 1, n do
        for i = 1, #list do
            local o = list[i]
            o.count = o.count + 1
        end
    end
end
local objs2 = {
    setmetatable({count = 5}, Cls),
    setmetatable({a = 1, count = 7}, Cls),
    setmetatable({}, Cls),
    setmetatable({b = 1, c = 2, d = 3, count = 1}, Cls),
}
bump_all(objs2, 30)
show(objs2[1].count, objs2[2].count, rawget(objs2[3], "count"), objs2[4].count, Cls.count)

local function swap_read(t, n)
    local s = 0
    for i = 1, n do
        local x, y = t.x, t.y
        s = s + x * 2 + y
        t.x, t.y = y, x
    end
    return s, t.x, t.y
end
show(swap_read({x = 1, y = 2}, 61))

local function tail_target(x, y) return x + y end
local function tail_from_inline(a, b)
    return tail_target(a * 2, b)
end
local function outer_with_dirty(n)
    local s, t = 0, 1
    for i = 1, n do
        t = t + i
        s = s + tail_from_inline(i, t)
        t = t * 2 % 1000
    end
    return s, t
end
show(outer_with_dirty(300))

local wide_parts = {}
for i = 1, 150 do
    wide_parts[#wide_parts + 1] = "local v" .. i .. " = n + " .. i
end
local wide = load("return function(n) " .. table.concat(wide_parts, " ") .. " return v1 + v150 end")()
local function narrow(n) return wide(n) end
local function back_to_narrow(n)
    local a, b, c = n, n + 1, n + 2
    if n > 0 then
        return narrow(a + b + c - 3 * n - 3)
    end
    return a
end
local function sink(d)
    if d == 0 then
        return narrow(d) + back_to_narrow(1)
    end
    local r = sink(d - 1)
    return r + 0
end
for _ = 1, 30 do sink(200) end
show(sink(3000))

local function spread_fast(n)
    local parts = {}
    for i = 1, n do
        local s = "k" .. (i % 7)
        parts[#parts + 1] = select("#", string.find(s, "k3"))
        local t = {string.find(s, "k(%d)")}
        parts[#parts + 1] = #t
        parts[#parts + 1] = tostring(string.find(s, "5"))
        local v = math.max(i % 3, 1)
        parts[#parts + 1] = v
    end
    return table.concat(parts, ",")
end
for _ = 1, 20 do spread_fast(10) end
show(spread_fast(14))

local function churn(n)
    local keep = {}
    local s = 0
    for i = 1, n do
        local p = {i % 100, i % 7}
        local e = {}
        local three = {i, i + 1, i + 2}
        e.v = p[1] + three[3]
        s = s + p[1] + p[2] + e.v + #three
        if i % 997 == 0 then
            keep[#keep + 1] = p
            keep[#keep + 1] = e
            collectgarbage("step")
        end
        if i % 20011 == 0 then
            collectgarbage()
        end
    end
    local k = 0
    for _, t in ipairs(keep) do
        k = k + (t[1] or 0) + (t.v or 0)
    end
    return s, k, #keep
end
show(churn(60000))

local function fresh_tables(n)
    local s = 0
    local holes = 0
    for i = 1, n do
        local t = {i, i * 2 % 7, -i}
        local u = t
        u[2] = 5
        s = s + t[1] + t[2] + t[3] + #t
        local h = {i, nil, i + 1}
        holes = holes + (h[3] or 0) + (h[2] or 100)
        local g = {nil, i}
        holes = holes + (g[2] or 0)
        local four = {i, i, i, i}
        s = s + #four + four[4]
        local q = {i, i + 0.5, "x"}
        s = s + q[1] + q[2] + #q[3] + (q[4] or 3)
    end
    return s, holes
end
show(fresh_tables(2000))

local function ret_fast(i)
    if i % 4 == 0 then
        return tostring(i)
    elseif i % 4 == 1 then
        return string.find("abcabc", "c", i % 3 + 1)
    elseif i % 4 == 2 then
        return select("#", i, i, i)
    end
    return math.max(i, 7)
end
local function tail_fast(n)
    local parts = {}
    for i = 1, n do
        local a, b = ret_fast(i)
        parts[#parts + 1] = tostring(a) .. ":" .. tostring(b)
        local packed = {ret_fast(i)}
        parts[#parts + 1] = #packed
        local ok, v = pcall(ret_fast, i)
        parts[#parts + 1] = tostring(ok) .. tostring(v)
    end
    return table.concat(parts, ",")
end
for _ = 1, 10 do tail_fast(12) end
show(tail_fast(12))
local co_fast = coroutine.wrap(function(x) return tostring(x * 2) end)
show(co_fast(21))
local hooked = 0
debug.sethook(function() hooked = hooked + 1 end, "r")
show(tail_fast(8))
debug.sethook()
show(hooked > 0)

local divisors = {3, 5, 6, 7, 10, 12, 97, 100, 641, 1000, 65535, 1000003, 2147483647}
local values = {0, 1, -1, 2, -2, 6, -6, 7, -7, 99, -99, 1000, -1000, 2147483646, -2147483648, math.maxinteger, math.mininteger, math.maxinteger - 1, math.mininteger + 1}
local seed = 12345
for _ = 1, 40 do
    seed = (seed * 1103515245 + 12345) % 2147483648
    values[#values + 1] = seed * 4294967296 + seed
    values[#values + 1] = -(seed * 65537)
end
local const_parts = {}
for _, d in ipairs(divisors) do
    local src = "return function(vals) local s, t = 0, 0 for r = 1, 3 do for i = 1, #vals do local v = vals[i] s = s ~ (v % " .. d .. ") t = t ~ (v // " .. d .. ") end end return s, t end"
    local f = load(src)()
    local s, t = f(values)
    const_parts[#const_parts + 1] = d .. "=" .. s .. "/" .. t
end
show(table.concat(const_parts, " "))

local function array_slots(n)
    local t, u = {}, {}
    for i = 1, 20 do t[i] = i; u[i] = i * 2 end
    local alias = t
    local s = 0
    for r = 1, n do
        local i = r % 20 + 1
        local v = t[i]
        i = i % 20 + 1
        t[i] = v + 1
        local w = u[i]
        if r % 13 == 0 then alias[i] = nil end
        u[i] = (w or 0) + 1
        local x = t[i]
        if x == nil then
            s = s + 1000
            t[i] = i
        else
            t[i] = x * 2 % 997
        end
        if r % 17 == 0 then t[#t + 1] = r end
        local y = t[i]
        t[i] = tostring(y)
        t[i] = tonumber(t[i])
        s = s + t[i] + u[i]
    end
    return s, #t
end
show(array_slots(3000))

local poly_fns = {
    function(x) return x + 3 end,
    function(x) return x * 2 end,
    function(x) return x / 2 end,
    function(x) if x > 1e15 then error("too big") end return x - 1 end,
}
local function poly_loop(n)
    local acc, errs = 1, 0
    for i = 1, n do
        local f = poly_fns[i % 4 + 1]
        local ok, v = pcall(f, acc)
        if ok then acc = v else errs = errs + 1; acc = 1 end
        acc = f(acc % 1000)
        if acc > 1000000 then acc = acc - 1000000 end
    end
    return acc, errs
end
show(poly_loop(4000))
poly_fns[2] = function(x) return tostring(x):len() end
show(poly_loop(4000))
local tb_count = 0
poly_fns[3] = function(x)
    if x == 7 then tb_count = tb_count + #debug.traceback("t") % 3 end
    return x
end
show(poly_loop(4000), tb_count > 0)

local function A(i, j)
    local ij = i + j - 1
    return 1.0 / (ij * (ij - 1) * 0.5 + i)
end
local function mat(x, n)
    local r = 0
    for i = 1, n do
        local a = 0
        for j = 1, n do
            a = a + x[j] * A(i, j)
        end
        r = r + a
    end
    return r
end
local function flipping(n)
    local x, s, parts = 0, 0, 0
    local i = 0
    while i < n do
        if i % 3 == 0 then
            x = i % 100 + 1
        elseif i % 3 == 1 then
            x = "v" .. (i % 7)
        else
            x = i * 0.5
        end
        if type(x) == "string" then
            s = s + #x
            parts = parts + 1
        else
            s = s + x
        end
        if i % 5000 == 0 then
            local junk = {}
            for k = 1, 200 do junk[k] = {k} end
        end
        i = i + 1
    end
    return s, parts
end
print(flipping(30000))
print(flipping(7))

local ints, floats, mixed = {}, {}, {}
for i = 1, 60 do
    ints[i] = 1
    floats[i] = 1.5
    if i % 2 == 0 then mixed[i] = i else mixed[i] = i + 0.5 end
end
show(string.format("%.6f", mat(ints, 60)))
for _ = 1, 5 do mat(floats, 60) end
show(string.format("%.6f", mat(floats, 60)))
for _ = 1, 5 do mat(mixed, 60) end
show(string.format("%.6f", mat(mixed, 60)))
show(string.format("%.6f", mat(ints, 60)))
