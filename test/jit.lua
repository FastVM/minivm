local sum = 0
for i = 1, 2000 do
    local p = {i, i * 2}
    sum = sum + p[1] + p[2]
end
assert(sum == 6003000)

local fs = 0.0
for i = 1, 2000 do
    local p = {i * 0.5, 1.5}
    fs = fs + p[1] * p[2]
end
assert(fs == 1500750.0)

local keep = {}
for i = 1, 2000 do
    local p = {i, -i}
    keep[i] = p
end
assert(keep[1500][1] == 1500 and keep[1500][2] == -1500 and #keep[7] == 2)

local function second(t)
    return t[2]
end
local s2 = 0
for i = 1, 2000 do
    local p = {i, i + 1, i + 2}
    s2 = s2 + second(p)
end
assert(s2 == 2003000)

local last
for i = 1, 2000 do
    last = {i}
end
assert(last[1] == 2000 and #last == 1)

local function tail_vals(i)
    if i <= 3000 then
        return i
    elseif i <= 3300 then
        return i, -i
    elseif i <= 3600 then
        return
    elseif i <= 3900 then
        return nil
    else
        return i * 0.5
    end
end
local tails = 0
for i = 1, 4200 do
    local p = {i, tail_vals(i)}
    if i <= 3000 then
        assert(#p == 2 and p[2] == i)
    elseif i <= 3300 then
        assert(#p == 3 and p[2] == i and p[3] == -i)
    elseif i <= 3900 then
        assert(#p == 1 and p[2] == nil)
    else
        assert(#p == 2 and p[2] == i * 0.5)
    end
    tails = tails + p[1]
end
assert(tails == 8822100)

local function bump(self, x)
    self.n = (self.n + x) % 1048576
    return self.n
end
local function bump_alias(a, b, x)
    local seen = a.n
    a.n = seen + x
    b.n = seen - x
    return a.n
end
local function bump_float(self, x)
    self.f = self.f + x
    return self.f
end
local cell = {n = 0, f = 0.5}
local other = {n = 0}
local got = 0
local want = 0
local plain = 0
local fgot = 0.0
for i = 1, 3000 do
    got = got + bump(cell, i)
    plain = (plain + i) % 1048576
    want = want + plain
    assert(bump_alias(other, other, i) == -i)
    other.n = 0
    fgot = fgot + bump_float(cell, 0.25)
end
assert(cell.n == plain and got == want and cell.f == 750.5 and fgot == 1126875.0)

local function field_k(o, x)
    return o.k + x
end
local lazy = {k = 1}
local lazy_cur = 1
local lazy_got = 0
local lazy_want = 0
local lazy_trace
for i = 1, 4000 do
    if i == 3000 then
        lazy.k = 1.5
        lazy_cur = 1.5
    elseif i == 3500 then
        lazy.k = nil
        lazy_cur = 7
        setmetatable(lazy, {__index = function(t, key)
            collectgarbage()
            lazy_trace = debug.traceback()
            return 7
        end})
    end
    lazy_got = lazy_got + field_k(lazy, i)
    lazy_want = lazy_want + lazy_cur + i
end
assert(lazy_got == lazy_want and lazy_trace:find("field_k", 1, true))

for _, n in ipairs({1, 3, 9, 17, 100, 129, 700}) do
    local sparse = {}
    for i = 1, n do
        sparse["k" .. i] = i
    end
    local seen = 0
    local total = 0
    for _ = 1, 40 do
        for _, v in pairs(sparse) do
            seen = seen + 1
            total = total + v
        end
    end
    assert(seen == 40 * n and total == 20 * n * (n + 1))
end

local function many(n)
    if n == 0 then
        return
    elseif n == 1 then
        return 10
    else
        return 10, 20, 30, 40, 50
    end
end
local grown = 0
for i = 1, 3000 do
    local one = {i}
    one[2] = i + 1
    one[3] = i + 2
    one[4] = i + 3
    one[#one + 1] = i + 4
    local two = {i, "x"}
    table.insert(two, i * 2)
    table.insert(two, 1, "front")
    local none = {i, many(0)}
    local single = {many(1)}
    local spread = {i, many(i % 3)}
    assert(#one == 5 and one[1] == i and one[4] == i + 3 and one[5] == i + 4)
    assert(#two == 4 and two[1] == "front" and two[2] == i and two[3] == "x" and two[4] == i * 2)
    assert(#none == 1 and #single == 1 and single[1] == 10)
    if i % 3 == 0 then
        assert(#spread == 1)
    elseif i % 3 == 1 then
        assert(#spread == 2 and spread[2] == 10)
    else
        assert(#spread == 6 and spread[6] == 50)
    end
    grown = grown + one[3] + two[4] + #spread
end
assert(grown == 13519500)

local cells = {}
for i = 1, 200 do
    cells[i] = i
end
local newindex_hits = 0
for pass = 1, 60 do
    for i = 1, 200 do
        cells[i] = cells[i] + (i % 3)
    end
    if pass == 20 then
        setmetatable(cells, {__newindex = function(t, k, v)
            newindex_hits = newindex_hits + 1
            rawset(t, k, v)
        end})
    elseif pass == 40 then
        for i = 1, 200 do
            cells[i] = cells[i] + 0.5
        end
    end
end
local cells_sum = 0
for i = 1, 200 do
    cells_sum = cells_sum + cells[i]
end
assert(cells_sum == 20100 + 60 * 201 + 100 and newindex_hits == 0)
local grow = {}
for round = 1, 30 do
    for i = 1, round * 4 do
        grow[i] = (grow[i] or 0) + 1
    end
end
assert(#grow == 120 and grow[1] == 30 and grow[4] == 30 and grow[5] == 29 and grow[120] == 1)

local seven = tonumber("7")
local hundred = tonumber("100")
for i = -3000, 3000 do
    local m7 = i % 7
    local q7 = i // 7
    local m100 = i % 100
    local q100 = i // 100
    local same = i
    same = same % 7
    assert(m7 == i % seven and q7 == i // seven and m100 == i % hundred and q100 == i // hundred and same == m7)
    local three = seven - 4
    local doubled = i * 2
    local scaled = i
    scaled = scaled * 8
    assert(i % 3 == i % three and i % 9 == i % (three * three) and i % 15 == i % (three * 5) and i % 5 == i % (three + 2))
    assert(doubled == i + i and scaled == doubled + doubled + doubled + doubled and i * 1 == i)
end

local ping = coroutine.wrap(function()
    for i = 1, 5000 do
        if i == 3000 then
            collectgarbage()
        end
        if i <= 4000 then
            coroutine.yield(i)
        elseif i <= 4500 then
            coroutine.yield(i + 0.5)
        else
            coroutine.yield("s" .. i)
        end
    end
    return "done"
end)
local ping_ints = 0
local ping_floats = 0.0
local ping_strs = 0
for i = 1, 5000 do
    local got = ping()
    if i <= 4000 then
        ping_ints = ping_ints + got
    elseif i <= 4500 then
        ping_floats = ping_floats + got
    else
        ping_strs = ping_strs + #got
    end
end
assert(ping_ints == 8002000 and ping_floats == 2125500.0 and ping_strs == 2500)
assert(ping() == "done" and not pcall(ping))

local echo = coroutine.wrap(function(x)
    while true do
        x = coroutine.yield(x * 2)
    end
end)
local echoed = 0
for i = 1, 4000 do
    echoed = echoed + echo(i)
end
assert(echoed == 16004000)

local outer = coroutine.wrap(function()
    local inner = coroutine.wrap(function()
        for i = 1, 3000 do
            coroutine.yield(i)
        end
    end)
    for _ = 1, 3000 do
        coroutine.yield(inner() + 1)
    end
end)
local nested_sum = 0
for _ = 1, 3000 do
    nested_sum = nested_sum + outer()
end
assert(nested_sum == 4504500)

local stepper = coroutine.create(function()
    for i = 1, 3000 do
        coroutine.yield(i)
    end
end)
local stepped = 0
for _ = 1, 3000 do
    local ok, v = coroutine.resume(stepper)
    assert(ok and coroutine.status(stepper) == "suspended")
    stepped = stepped + v
end
assert(stepped == 4501500)

local faulty = coroutine.wrap(function()
    for i = 1, 3000 do
        if i == 2500 then
            error("stop here", 0)
        end
        coroutine.yield(i)
    end
end)
local faults = 0
for i = 1, 2500 do
    local ok, v = pcall(faulty)
    if ok then
        faults = faults + v
    else
        assert(i == 2500 and v == "stop here")
    end
end
assert(faults == 3123750)

collectgarbage()
local base_kb = collectgarbage("count")
local held
for i = 1, 300000 do
    local s = 0
    for j = 1, 20 do
        s = s + j
    end
    held = {s, i}
end
assert(held[1] == 210 and held[2] == 300000)
assert(collectgarbage("count") - base_kb < 8192)

local acc = 0
for i = 1, 2000 do
    local p = {i}
    local q = p
    q[1] = q[1] + 1
    acc = acc + p[1]
end
assert(acc == 2003000)

local mixed = 0
for i = 1, 2000 do
    local p = {i, "x"}
    if p[3] == nil then
        mixed = mixed + 1
    end
    mixed = mixed + #p[2]
end
assert(mixed == 4000)

local ov = 0
for i = 1, 2000 do
    local p = {i}
    p = i
    ov = ov + p
end
assert(ov == 2001000)

local ln = 0
for i = 1, 2000 do
    local p = {i, i}
    ln = ln + #p
end
assert(ln == 4000)

local ok = pcall(function()
    for i = 1, 2000 do
        local p = {i}
        local z = i // (i - 1500)
        p[1] = z
    end
end)
assert(not ok)

local mt_add = {__call = function(self, x) return x + self.k end}
local mt_mul = {__call = function(self, x) return x * self.k end}
local objs = {setmetatable({k = 3}, mt_add), setmetatable({k = 2}, mt_mul)}
local callsum = 0
for i = 1, 3000 do
    callsum = callsum + objs[i % 2 + 1](i)
    if i == 1000 then
        mt_add.__call = function(self, x) return x - self.k end
    end
    if i == 2000 then
        setmetatable(objs[1], mt_mul)
    end
end
local expect = 0
for i = 1, 3000 do
    if i % 2 == 1 then
        expect = expect + i * 2
    elseif i <= 1000 then
        expect = expect + i + 3
    elseif i <= 2000 then
        expect = expect + i - 3
    else
        expect = expect + i * 3
    end
end
assert(callsum == expect)

local Vm = {}
Vm.__index = Vm
local function vm_new(v)
    return setmetatable({v = v}, Vm)
end
Vm.__add = function(a, b) return vm_new(a.v + b.v) end
Vm.__lt = function(a, b) return a.v < b.v end
Vm.__le = function(a, b) if a.v <= b.v then return 1 end return nil end
Vm.__eq = function(a, b) return a.v == b.v end
Vm.__len = function(a) return a.v * 2 end
Vm.__unm = function(a) return vm_new(-a.v) end
local vx, vy = vm_new(1), vm_new(2)
local vlazy = setmetatable({}, {__index = function(_, k) return k * 2 end})
local vsum = 0
for i = 1, 3000 do
    vsum = vsum + vlazy[i % 5]
    local vz = vx + vy
    if vx < vy then vsum = vsum + 1 end
    if vy <= vx then vsum = vsum + 100 end
    if vx <= vy then vsum = vsum + 2 end
    if vx == vm_new(1) then vsum = vsum + 3 end
    if i == 2000 then vx = vm_new(5) end
    vsum = vsum + #vz + (-vz).v
end
assert(vsum == 2000 * 9 + 1000 * 107 + 12000)

local coerced = 0
local coerced_errs = 0
for i = 1, 3000 do
    coerced = coerced + ("10" + i) - i + ("0x10" * 2) + ("1.5" + i) % 1
    if not pcall(function() return "7" // (i % 2) end) then
        coerced_errs = coerced_errs + 1
    end
end
assert(coerced == 3000 * (10 + 32 + 0.5) and math.type("10" + 1) == "integer" and coerced_errs == 1500)

local nan = 0.0 / 0.0
local nanhits = 0
for i = 1, 3000 do
    local v = i * 0.5
    if i % 3 == 0 then
        v = nan
    end
    if 4.0 < v then
        nanhits = nanhits + 1
    end
    if 4.0 <= v then
        nanhits = nanhits + 1
    end
    if v < 1e9 then
        nanhits = nanhits + 1
    end
end
assert(nanhits == 5989)

local function idx(a, b)
    local c = a * 2 + b
    return c.x
end
local function outer(i)
    return idx(i, 1) + 1
end
local line = ":" .. (debug.getinfo(idx, "S").linedefined + 2) .. ": attempt to index"
local where = 0
for i = 1, 2000 do
    local okc, msg = pcall(outer, i)
    if not okc and string.find(msg, line, 1, true) then
        where = where + 1
    end
end
assert(where == 2000)

local gen = coroutine.wrap(function(first)
    local got = first
    for i = 1, 3000 do
        if i % 1000 == 0 then
            got = coroutine.yield("s" .. i)
        else
            got = coroutine.yield(i + got)
        end
    end
    return "end"
end)
local gsum = 0
local strs = 0
local v = gen(0)
for i = 1, 3000 do
    if type(v) == "string" then
        strs = strs + 1
    else
        gsum = gsum + v
    end
    v = gen(1)
end
assert(v == "end" and strs == 3 and gsum == 4498496)
local okd, msgd = pcall(gen, 1)
assert(not okd and string.find(msgd, "dead coroutine", 1, true))

local pair = coroutine.wrap(function()
    for i = 1, 2000 do
        coroutine.yield(i, -i)
    end
end)
local psum = 0
for _ = 1, 2000 do
    local a, b = pair()
    psum = psum + a * 2 + b
end
assert(psum == 2001000)

local inner = coroutine.wrap(function()
    for i = 1, 4000 do
        coroutine.yield(i)
    end
end)
local outer_gen = coroutine.wrap(function()
    for _ = 1, 2000 do
        coroutine.yield(inner() + inner())
    end
end)
local nsum = 0
for _ = 1, 2000 do
    nsum = nsum + outer_gen()
end
assert(nsum == 8002000)

local f1, f2, f3, f4, f5, f6 = 0.5, 1.5, 2.5, 3.5, 4.5, 5.5
local f7, f8, f9, f10, f11, f12 = 6.5, 7.5, 8.5, 9.5, 10.5, 11.5
for i = 1, 3000 do
    local s = i * 0.25
    f1, f2, f3, f4 = f2 - s, f3 * 0.5, f4 + f1, f5 / 2.0
    f5, f6, f7, f8 = f6 - f7, f7 + s, f8 * 0.25, f9 - f10
    f9, f10, f11, f12 = f10 + f11, f11 - s, f12 * 0.5, f1 + f2
end
local fsum2 = f1 + f2 + f3 + f4 + f5 + f6 + f7 + f8 + f9 + f10 + f11 + f12
assert(fsum2 == -7491.078125)

local ht = {}
for i = 1, 500 do
    ht["k" .. i] = i
end
local function count_pairs(t)
    local n, s = 0, 0
    for _, v in pairs(t) do
        n = n + 1
        if type(v) == "number" then
            s = s + v
        end
    end
    return n, s
end
for _ = 1, 30 do
    local n, s = count_pairs(ht)
    assert(n == 500 and s == 125250)
end
for k, v in pairs(ht) do
    if v % 2 == 0 then
        ht[k] = v * 2
    end
end
local _, s2 = count_pairs(ht)
assert(s2 == 125250 + 62750)
ht.k7 = "seven"
local n3, s3 = count_pairs(ht)
assert(n3 == 500 and s3 == 125250 + 62750 - 7)
for k, v in pairs(ht) do
    if type(v) == "number" and v % 3 == 0 then
        ht[k] = nil
    end
end
local kept = 0
for _ in pairs(ht) do
    kept = kept + 1
end
local expect_kept = 0
for i = 1, 500 do
    local v = i
    if i % 2 == 0 then
        v = i * 2
    end
    if i == 7 or v % 3 ~= 0 then
        expect_kept = expect_kept + 1
    end
end
assert(kept == expect_kept)
local seen = 0
local function touch(v)
    seen = seen + 1
    return v
end
for _ = 1, 20 do
    for _, v in pairs(ht) do
        touch(v)
    end
end
assert(seen == 20 * kept)
local nested = 0
for _ in pairs(ht) do
    for _ in pairs(ht) do
        nested = nested + 1
    end
end
assert(nested == kept * kept)
for i = 501, 3000 do
    ht["k" .. i] = i
end
local n4 = 0
for _ in pairs(ht) do
    n4 = n4 + 1
end
assert(n4 == kept + 2500)

local handle = io.stdout
local plain_rows = {10, 20, 30}
local seen_rows = 0
for i = 1, 300 do
    local row = plain_rows[(i % 3) + 1]
    local odd = handle[(i % 2) + 1]
    seen_rows = seen_rows + row
    assert(odd == nil)
end
assert(seen_rows == 6000)

local stops = {}
for i = 1, 40 do
    stops["s" .. i] = i
end
local resumed = 0
for _ = 1, 20 do
    local mid
    local walked = 0
    for k in pairs(stops) do
        walked = walked + 1
        if walked == 17 then
            mid = k
            break
        end
    end
    local k, v = next(stops, mid)
    while k ~= nil do
        resumed = resumed + v
        walked = walked + 1
        k, v = next(stops, k)
    end
    assert(walked == 40)
end
local whole = 0
for _, v in pairs(stops) do
    whole = whole + v
end
assert(whole == 820)

local outer = coroutine.wrap(function()
    local inner = coroutine.wrap(function()
        for i = 1, 300 do
            coroutine.yield(i, -i)
        end
    end)
    for _ = 1, 300 do
        local a, b = inner()
        coroutine.yield(a + b + 1)
    end
end)
local osum = 0
for _ = 1, 300 do
    osum = osum + outer()
end
assert(osum == 300)
local short = coroutine.wrap(function()
    for i = 1, 50 do
        coroutine.yield(i)
    end
    return "done"
end)
local ssum = 0
for _ = 1, 50 do
    ssum = ssum + short()
end
assert(ssum == 1275 and short() == "done")
local dead_ok, dead_err = pcall(short)
assert(not dead_ok and string.find(dead_err, "dead coroutine") ~= nil)
local guarded = coroutine.wrap(function()
    for i = 1, 100 do
        local ok, v = pcall(coroutine.yield, i)
        assert(ok and v == nil)
    end
end)
local gsum2 = 0
for _ = 1, 100 do
    gsum2 = gsum2 + guarded()
end
assert(gsum2 == 5050)
local nothing = coroutine.wrap(function()
    for _ = 1, 100 do
        coroutine.yield()
    end
end)
local ncount = 0
for _ = 1, 100 do
    ncount = ncount + select("#", nothing())
end
assert(ncount == 0)
local main_ok = pcall(coroutine.yield, 1)
assert(not main_ok)

local bad = setmetatable({}, {__call = function(self, x) return x.missing.field end})
local errs = 0
for i = 1, 2000 do
    local okc, msg = pcall(bad, {})
    if not okc and string.find(msg, "missing") then
        errs = errs + 1
    end
end
assert(errs == 2000)

local ints = {}
for i = 1, 3000 do
    ints[i] = i
end
local isum = 0
for i = 1, 3000 do
    ints[i] = ints[i] + 1
    isum = isum + ints[i]
end
assert(isum == 4504500)
ints[1500] = 1.5
assert(ints[1500] == 1.5 and ints[1499] == 1500 and ints[3000] == 3001 and #ints == 3000)
for i = 1, 3000 do
    ints[i] = i * 0.5
end
local fsum3 = 0
for i = 1, 3000 do
    fsum3 = fsum3 + ints[i]
end
assert(fsum3 == 2250750.0)
local strs2 = {}
for i = 1, 300 do
    strs2[i] = tostring(i)
end
collectgarbage()
collectgarbage()
assert(strs2[277] == "277")
table.sort(strs2)
assert(strs2[1] == "1" and strs2[2] == "10" and strs2[300] == "99")
table.insert(strs2, 1, "x")
assert(strs2[1] == "x" and strs2[2] == "1" and #strs2 == 301)
assert(table.remove(strs2) == "99" and #strs2 == 300)
assert(table.concat(strs2, "", 2, 4) == "110100")
local halves = {}
for i = 1, 50 do
    halves[i] = i * 0.5
end
local hsum = 0
for _, v in ipairs(halves) do
    hsum = hsum + v
end
assert(hsum == 637.5)
local ksum = 0
for k in pairs(halves) do
    ksum = ksum + k
end
assert(ksum == 1275)
assert(select("#", table.unpack(halves, 1, 10)) == 10)
halves[50] = nil
assert(#halves == 49 and halves[49] == 24.5)
local held_tabs = {}
for i = 1, 200 do
    held_tabs[i] = {i}
end
collectgarbage()
assert(held_tabs[150][1] == 150)
local weak = setmetatable({}, {__mode = "v"})
for i = 1, 10 do
    weak[i] = {}
end
collectgarbage()
collectgarbage()
assert(weak[1] == nil)

local hash_parts = {"", "a", "bc", "def", "ghij", "klmno", "pqrstu", "vwxyz01", "23456789", "abcdefghi", "0123456789abcdef", "0123456789abcdefg", "the quick brown fox jumps over"}
local hashed = {}
for i = 1, #hash_parts do
    rawset(hashed, hash_parts[i] .. "!", i)
end
for _ = 1, 300 do
    for i = 1, #hash_parts do
        local k = hash_parts[i] .. "!"
        assert(hashed[k] == i)
        assert(rawget(hashed, hash_parts[i] .. "!") == i)
    end
end
local filled = {}
for i = 1, 3000 do
    filled["key" .. i] = i
end
local fsum = 0
for i = 1, 3000 do
    fsum = fsum + filled["key" .. i]
end
assert(fsum == 4501500)
local churn = {}
for i = 1, 5000 do
    local k = "c" .. i
    churn[k] = i
    if i % 3 ~= 0 then
        churn[k] = nil
    end
end
local churn_n = 0
local churn_sum = 0
for k, v in pairs(churn) do
    churn_n = churn_n + 1
    churn_sum = churn_sum + v
    assert(k == "c" .. v)
end
assert(churn_n == 1666 and churn_sum == 4165833)
for i = 1, 5000 do
    assert((churn["c" .. i] ~= nil) == (i % 3 == 0))
end

local function pick_sum(...)
    local s = 0
    for i = 1, select("#", ...) do
        local v = select(i, ...)
        if v == nil then
            s = s + 1000
        else
            s = s + v
        end
    end
    return s, select("#", 0, ...)
end
local picked = 0
local counted = 0
for i = 1, 4000 do
    local s, c
    if i <= 2000 then
        s, c = pick_sum(i, 2, 3)
    elseif i <= 3000 then
        s, c = pick_sum(0.5, i, nil)
    else
        s, c = pick_sum()
    end
    picked = picked + s
    counted = counted + c
end
assert(picked == 2000 * 5 + 2001000 + 1000 * 1000.5 + 2500500 and counted == 2000 * 4 + 1000 * 4 + 1000)
assert(not pcall(function(...) return select(0, ...) end, 1))
local function second_of(...)
    local v = select(2, ...)
    return v
end
local seconds = 0
for i = 1, 3000 do
    local v
    if i <= 1000 then
        v = second_of(i, i)
    elseif i <= 2000 then
        v = second_of(i, 0.5)
    else
        v = second_of(i)
    end
    if v ~= nil then
        seconds = seconds + v
    end
end
assert(seconds == 500500 + 500)
local function mix_sum(...)
    local s = 0
    for i = 1, select("#", ...) do
        local v = select(i, ...)
        local t = math.type(v)
        if t == "integer" then
            s = s + v
        elseif t == "float" then
            s = s + v * 4
        elseif type(v) == "string" then
            s = s + #v * 100
        elseif v == true then
            s = s + 10000
        end
    end
    return s
end
local mixed_sum = 0
for i = 1, 4000 do
    if i <= 2500 then
        mixed_sum = mixed_sum + mix_sum(i, "ab", 0.25, "c")
    else
        mixed_sum = mixed_sum + mix_sum(true, i, 0.5, "xyz")
    end
end
assert(mixed_sum == 3126250 + 2500 * 301 + 1500 * 10302 + 4875750)

local sparse_t = {}
for i = 1, 200 do
    sparse_t[i * 1000] = i
end
collectgarbage()
for _ = 1, 30 do
    for i = 1, 200 do
        sparse_t[i * 1000] = sparse_t[i * 1000] + 1
    end
end
local sparse_sum = 0
for i = 1, 200 do
    sparse_sum = sparse_sum + sparse_t[i * 1000]
end
assert(sparse_sum == 20100 + 200 * 30)
for i = 1, 200 do
    sparse_t[i * 1000] = "s" .. i
end
collectgarbage()
collectgarbage()
for i = 1, 200 do
    assert(sparse_t[i * 1000] == "s" .. i)
end
sparse_t[5000] = nil
for i = 1, 200 do
    sparse_t[i * 1000] = i
end
assert(sparse_t[5000] == 5 and sparse_t[200000] == 200)

local MetaA = {}
local MetaB = {}
local function ma_new(v)
    return setmetatable({v = v}, MetaA)
end
local function mb_new(v)
    return setmetatable({v = v}, MetaB)
end
MetaA.__add = function(a, b) return ma_new(a.v + b) end
MetaA.__sub = function(a, b) return a.v - b end
MetaB.__add = function(a, b) return mb_new(a.v * b) end
MetaB.__sub = function(a, b) return "s" .. b end
local function meta_run(n)
    local x = ma_new(0)
    local total = 0
    for i = 1, n do
        if i == 1500 then
            MetaA.__add = function(a, b) return ma_new(a.v + 2 * b) end
        elseif i == 2000 then
            collectgarbage()
        elseif i == 2500 then
            x = mb_new(1)
        end
        x = x + 1
        local d = x - 1
        if type(d) == "number" then
            total = total + d
        else
            total = total + #d
        end
    end
    return x.v, total
end
local MetaR = {}
MetaR.__sub = function(a, b) return a.v - b end
local function rep_same(n)
    local t = setmetatable({v = 0}, MetaR)
    local s = 0
    for i = 1, n do
        t.v = i
        s = s + (t - 1)
    end
    return s
end
local function rep_fresh(n)
    local s = 0
    for i = 1, n do
        local t = setmetatable({v = i}, MetaR)
        s = s + (t - 1)
    end
    return s
end
local function rep_call(n)
    local c = setmetatable({v = 0}, {__call = function(self, b) return self.v - b end})
    local s = 0
    for i = 1, n do
        c.v = i
        s = s + c(1)
    end
    return s
end
for _ = 1, 3 do
    assert(rep_same(100) == 4950 and rep_fresh(100) == 4950 and rep_call(100) == 4950)
end
local mv, mt_total = meta_run(4000)
local ref_v, ref_total, ref_step = 0, 0, 1
for i = 1, 4000 do
    if i == 1500 then
        ref_step = 2
    end
    if i >= 2500 then
        ref_total = ref_total + 2
    else
        ref_v = ref_v + ref_step
        ref_total = ref_total + ref_v - 1
    end
end
assert(mv == 1 and mt_total == ref_total)

local MetaC = {}
MetaC.__add = function(a, b)
    if b == 777 then
        error("boom")
    end
    return a.v + b
end
local function meta_err(n)
    local c = setmetatable({v = 1}, MetaC)
    local s = 0
    for i = 1, n do
        s = s + (c + i)
    end
    return s
end
assert(meta_err(700) == 700 + 245350)
local err_line = ":" .. (debug.getinfo(MetaC.__add, "S").linedefined + 2) .. ": boom"
for _ = 1, 3 do
    local okm, msgm = pcall(meta_err, 1000)
    assert(not okm and string.find(msgm, err_line, 1, true), msgm)
end

local function cell_run(n)
    local count = 0
    local scale = 1
    local function bump(x)
        count = count + x
        return count
    end
    local function rescale(x)
        local function inner()
            scale = scale + 1
        end
        inner()
        return x * scale
    end
    local seen = 0
    for i = 1, n do
        local c = bump(i)
        seen = seen + c - count
        local r = rescale(i)
        seen = seen + r - i * scale
        if i % 500 == 0 then
            count = count - 1
        end
    end
    return count, scale, seen
end
for _ = 1, 3 do
    local cnt, sc, sn = cell_run(3000)
    assert(cnt == 4501500 - 6 and sc == 3001 and sn == 0)
end
local function cell_kind(n)
    local v = 0
    local function poke(i)
        if i == n // 2 then
            v = v + 0.5
        else
            v = v + 1
        end
        return i
    end
    local s = 0
    for i = 1, n do
        v = v + 1
        s = s + poke(i)
        s = s + v
    end
    return v, s
end
for _ = 1, 3 do
    local v, s = cell_kind(3000)
    assert(v == 5999.5 and s == 13503749.5)
end
local function cell_read(n)
    local v = 0
    local function peek(i)
        return i + v
    end
    local s = 0
    for i = 1, n do
        v = v + 1
        s = s + peek(i)
    end
    return v, s
end
for _ = 1, 3 do
    local v, s = cell_read(3000)
    assert(v == 3000 and s == 9003000)
end
local function cell_forward(n)
    local shared = 0
    local half = 0.5
    local function make(start)
        local v = start
        local function step(by)
            v = v + by
            return v
        end
        local function read()
            return v
        end
        return step, read
    end
    local step, read = make(0)
    local function both(k)
        shared = shared + k
        return shared
    end
    local function pass(x, k)
        shared = shared + k
        return x
    end
    local function widen(k)
        half = half + k
        return half
    end
    local s = 0
    local f = 0.0
    for i = 1, n do
        s = s + step(i % 3) - read()
        s = s + both(1) - shared
        s = s + pass(shared, 2) - shared
        half = half * 1.0
        f = f + widen(0.25) - half
    end
    return s, f, shared, read(), half
end
for _ = 1, 3 do
    local s, f, shared, v, half = cell_forward(3000)
    assert(s == -6000 and f == 0.0 and shared == 9000 and v == 3000 and half == 750.5)
end
local function cell_nested(n)
    local v = 0
    local function set(x)
        v = x
    end
    local function twice(x)
        local a = v
        set(a + x)
        return v + a
    end
    local s = 0
    for _ = 1, n do
        s = s + twice(1)
    end
    return s, v
end
for _ = 1, 3 do
    local s, v = cell_nested(3000)
    assert(s == 9000000 and v == 3000)
end

local function sparse_clear(n)
    local t = {}
    for i = 1, 64 do
        t[i * 1000] = i
    end
    local removed = 0
    for i = 1, n do
        local k = (i % 64 + 1) * 1000
        if t[k] ~= nil then
            removed = removed + 1
        end
        t[k] = nil
        if i % 3 == 0 then
            t[k] = i
        end
    end
    local count, sum = 0, 0
    for k, v in pairs(t) do
        count = count + 1
        sum = sum + k + v
    end
    return removed, count, sum, t[2000], #t
end
for _ = 1, 3 do
    local removed, count, sum, at, len = sparse_clear(3000)
    assert(removed == 1042 and count == 22 and sum == 818307 and at == nil and len == 0)
end

local MetaY = {}
MetaY.__add = function(a, b)
    coroutine.yield(b)
    return a.v + b
end
local yielder = coroutine.wrap(function(n)
    local y = setmetatable({v = 10}, MetaY)
    local s = 0
    for i = 1, n do
        s = s + (y + i)
    end
    return "sum", s
end)
local yielded = 0
for i = 1, 3000 do
    yielded = yielded + yielder(3000)
end
local tag, ysum = yielder()
assert(yielded == 4501500 and tag == "sum" and ysum == 30000 + 4501500)

local VecT = {}
local vbias = 1
local function vnew(x, y)
    return setmetatable({x = x + vbias, y = y}, VecT)
end
local voff = 1
VecT.__add = function(a, b)
    return vnew(a.x + b.x + voff, a.y + b.y)
end
VecT.__mul = function(a, k)
    return vnew(a.x * k - vbias, a.y * k)
end
local function vec_run(n)
    local p, v = vnew(0, 0), vnew(1, 1)
    for i = 1, n do
        p = p + v * 0.5
        if i % 1000 == 0 then
            collectgarbage()
        end
    end
    return p.x, p.y
end
for _ = 1, 3 do
    local px, py = vec_run(3000)
    assert(px == 1 + 3000 * 3.0 and py == 1500.0)
end

do
local function fresh_merge(n, long)
    local s = 0
    for i = 1, n do
        local p = long
        if i % 2 == 0 then
            p = {i, i + 1, i + 2}
        end
        local a = p[1]
        local b = p[2]
        local c = p[3]
        s = s + a * 3 + b * 2 + c
    end
    return s
end
local fresh_long = {}
for i = 1, 40 do
    fresh_long[i] = i * 7
end
for _ = 1, 3 do
    assert(fresh_merge(4000, fresh_long) == 2000 * 70 + 6 * 4002000 + 2000 * 4)
end

end

do
local SnugA, SnugB = {}, {}
SnugA.__index = SnugA
SnugB.__index = SnugB
local snug_dead = 0
local snug_gc = {__gc = function() snug_dead = snug_dead + 1 end}
local snug_guard = {__metatable = "locked"}
local function snug_make(x, y, meta)
    return setmetatable({x = x, y = y}, meta)
end
local function snug_run(n)
    local kept = {}
    local s = 0
    for i = 1, n do
        local meta = SnugA
        if i % 3 == 0 then
            meta = SnugB
        elseif i % 1000 == 1 then
            meta = snug_gc
        end
        local p = snug_make(i, i * 0.5, meta)
        assert(getmetatable(p) == meta and p.x == i and p.y == i * 0.5 and p.z == nil)
        p.x = p.x + 1
        if i % 7 == 0 then
            p.z, p.w = "z", {i}
            p.x = nil
            p.v = i
            kept[#kept + 1] = p
        elseif i % 11 == 0 then
            p.y = "s" .. i
            kept[#kept + 1] = p
        end
        s = s + (p.x or 0)
        local one = {only = i}
        local twice = {a = i, a = i + 1}
        local hole = {a = nil, b = i}
        local many = {a = 1, b = 2, c = 3, d = i}
        s = s + one.only + twice.a + hole.b + many.d
        assert(hole.a == nil and next(one) == "only" and rawlen(one) == 0)
    end
    collectgarbage()
    for i = 1, #kept do
        local p = kept[i]
        if p.z then
            assert(p.x == nil and p.v == p.w[1] and p.y == p.v * 0.5)
            local count = 0
            for _ in pairs(p) do
                count = count + 1
            end
            assert(count == 4)
        else
            assert(p.y == "s" .. (p.x - 1))
        end
    end
    return s
end
for _ = 1, 3 do
    assert(snug_run(6000) == 87452572)
end
collectgarbage()
collectgarbage()
assert(snug_dead == 12, snug_dead)
for i = 1, 300 do
    local p = setmetatable({x = i}, snug_guard)
    assert(getmetatable(p) == "locked" and not pcall(setmetatable, p, SnugA) and p.x == i)
end

end

do
local Pt = {}
Pt.__index = Pt
local hits = 0
local function pt(x, y)
    return setmetatable({x = x, y = y}, Pt)
end
Pt.__add = function(a, b) return pt(a.x + b.x, a.y + b.y) end
Pt.__sub = function(a, b) return pt(a.x - b.x, a.y - b.y) end
Pt.__mul = function(a, k) return pt(a.x * k, a.y * k) end
local function swap(p) return {x = p.y, y = p.x} end
local function pick(p, q, c) if c then return p end return q end
local held = {}
local function defer_run(n, stop)
    local acc, step = pt(0, 0), pt(1, 2)
    local s = 0
    for i = 1, n do
        local t = step * 2 - step
        acc = acc + t
        local u = {x = i, y = t}
        assert(u.y == t and rawequal(u.y, t) and u.y.x == 1)
        local w = swap(t)
        local same = w
        same.x = same.x + 1
        assert(w.x == t.y + 1 and w.y == t.x)
        local r = pick(t, w, i % 3 == 0)
        if i % 3 == 0 then
            assert(rawequal(r, t) and getmetatable(r) == Pt)
        else
            assert(rawequal(r, w) and getmetatable(r) == nil)
        end
        if i % 100 == 0 then
            held[#held + 1] = t
            held[#held + 1] = r
            t.x = -i
            assert(held[#held - 1].x == -i)
        end
        if i == stop then
            local bad = t + nil
        end
        local v = {x = i % 5, y = i}
        if v.x > 3 then
            v = {x = v.y, y = v.x}
        end
        local missing = v.z
        assert(missing == nil)
        s = s + v.x + acc.y - acc.x
    end
    return acc.x, acc.y, s
end
for _ = 1, 3 do
    local ax, ay, s = defer_run(3000)
    assert(ax == 3000 and ay == 6000 and s == 4501500 + 900900 + 3600)
end
collectgarbage()
assert(#held == 180)
for i = 1, 180, 2 do
    assert(held[i].x == -(((i - 1) // 2 % 30 + 1) * 100) and held[i].y == 2)
end
for _ = 1, 3 do
    local ok, msg = pcall(defer_run, 3000, 2500)
    assert(not ok and string.find(msg, "index a nil value", 1, true), msg)
end
local slow_new = {__index = function(t, k) hits = hits + 1 collectgarbage() return t.x * 10 end}
local function defer_exit(n)
    local s = 0
    for i = 1, n do
        local p = setmetatable({x = i, y = "s" .. i % 7}, slow_new)
        local q = p
        if i % 400 == 0 then
            s = s + p.gone
        end
        s = s + #q.y + p.x
        assert(rawequal(p, q))
    end
    return s
end
for _ = 1, 3 do
    assert(defer_exit(2000) == 2 * 2000 + 2001000 + 60000)
end
assert(hits == 15)
local function defer_yield(n)
    return coroutine.wrap(function()
        local total = pt(0, 0)
        for i = 1, n do
            local d = pt(i, -i)
            local e = d * 2
            if i % 10 == 0 then
                coroutine.yield(e)
            end
            total = total + e - d
        end
        coroutine.yield(total)
    end)
end
local gen_pt = defer_yield(2000)
for i = 1, 200 do
    local e = gen_pt()
    assert(e.x == i * 20 and e.y == -i * 20 and getmetatable(e) == Pt)
end
local pt_total = gen_pt()
assert(pt_total.x == 2001000 and pt_total.y == -2001000)
local function defer_many(n)
    local s = 0
    for i = 1, n do
        local a, b, c, d, e, f = {v = i}, {v = 2}, {v = 3}, {v = 4}, {v = 5}, {v = 6}
        local g = a
        a = b
        b = g
        local h, j, k = g, g, g
        s = s + a.v * b.v + c.v + d.v + e.v + f.v + h.v + j.v + k.v
        c.v = "x"
        assert(c.v == "x" and d.v == 4)
    end
    return s
end
for _ = 1, 3 do
    assert(defer_many(2000) == 5 * 2001000 + 18 * 2000)
end
end

do
local Open = {}
Open.__index = Open
local function open_id(...)
    return ...
end
local function defer_open(n)
    local s = 0
    for i = 1, n do
        local t = {setmetatable({x = i, y = 2}, Open)}
        local u, v = open_id(setmetatable({x = i, y = 3}, Open))
        s = s + t[1].x + t[1].y + u.x + u.y
        assert(v == nil and getmetatable(u) == Open and getmetatable(t[1]) == Open)
    end
    return s
end
for _ = 1, 3 do
    assert(defer_open(1000) == 1006000)
end
local function defer_fields(n)
    for i = 1, n do
        local a, b, c, d = {v = 1}, {v = 2}, {v = 3}, {v = 4}
        local p, q, r, t = a.v, b.v, c.v, d.v
        a.v = 10 b.v = 20 c.v = 30 d.v = 40
        assert(p == 1 and q == 2 and r == 3 and t == 4, i)
        assert(a.v == 10 and b.v == 20 and c.v == 30 and d.v == 40, i)
    end
end
for _ = 1, 3 do
    defer_fields(1500)
end
local function defer_capture(n)
    local fs = {}
    for i = 1, n do
        local p = {x = i, y = i}
        local q = {x = p, y = 1}
        if i % 50 == 0 then
            fs[#fs + 1] = function() p.x = p.x + 1 return q.x.x end
        end
    end
    local s = 0
    for i = 1, #fs do
        s = s + fs[i]()
    end
    return s
end
for _ = 1, 3 do
    assert(defer_capture(2000) == 50 * 820 + 40)
end
end

do
local Cmp = {}
Cmp.__index = Cmp
local function cmp_new(v)
    return setmetatable({v = v}, Cmp)
end
Cmp.__lt = function(a, b) return a.v < b.v end
Cmp.__le = function(a, b) if a.v <= b.v then return a end return nil end
Cmp.__eq = function(a, b) return a.v == b.v end
Cmp.__len = function(a) return a.v end
Cmp.__unm = function(a, b) assert(rawequal(a, b)) return cmp_new(-a.v) end
local function cmp_loop(n, x, y, change)
    local lt, le, eq, ne, len, neg = 0, 0, 0, 0, 0, 0
    for i = 1, n do
        if i == n // 2 then
            x, y = change(x, y)
        end
        if x < y then lt = lt + 1 end
        if x <= y then le = le + 1 end
        if x == y then eq = eq + 1 end
        if x ~= y then ne = ne + 1 end
        local both = x > y or not (x >= y)
        if both then lt = lt + 1000000 end
        len = len + #x
        neg = neg + (-y).v
    end
    return lt, le, eq, ne, len, neg
end
local function same(...)
    local want = {...}
    return function(...)
        for i = 1, #want do
            assert(want[i] == select(i, ...), i)
        end
    end
end
for _ = 1, 3 do
    same(4000004000, 4000, 0, 4000, 4000, -8000)(cmp_loop(4000, cmp_new(1), cmp_new(2), function(x, y) return x, y end))
    same(4000001999, 1999, 0, 4000, 1999 + 2001 * 2, -1999 * 2 - 2001)(cmp_loop(4000, cmp_new(1), cmp_new(2), function(x, y) return y, x end))
    same(1999001999, 4000, 2001, 1999, 1999 + 2001 * 2, -8000)(cmp_loop(4000, cmp_new(1), cmp_new(2), function(_, y) return y, y end))
    same(1999001999, 4000, 2001, 1999, 1999 + 2001 * 2, -8000)(cmp_loop(4000, cmp_new(1), cmp_new(2), function(_, y) return cmp_new(2), y end))
    same(4000004000, 4000, 0, 4000, 1999 + 2001 * 1.5, -8000)(cmp_loop(4000, cmp_new(1), cmp_new(2), function(_, y) return cmp_new(1.5), y end))
end
local function len_mixed(n)
    local plain, fancy = {1, 2, 3}, cmp_new(10)
    local s = 0
    for i = 1, n do
        local t = fancy
        if i > n // 2 and i % 2 == 0 then
            t = plain
        end
        s = s + #t
    end
    return s
end
for _ = 1, 3 do
    assert(len_mixed(4000) == 30000 + 3000)
end
local old_lt = Cmp.__lt
local function lt_count(n)
    local x, y = cmp_new(1), cmp_new(2)
    local c = 0
    for i = 1, n do
        if i == 1000 then
            Cmp.__lt = function() return 0 end
        elseif i == 2000 then
            Cmp.__lt = function() end
        elseif i == 3000 then
            Cmp.__lt = function(a, b) return a.v > b.v, true end
        end
        if x < y then
            c = c + 1
        end
    end
    Cmp.__lt = old_lt
    return c
end
for _ = 1, 3 do
    assert(lt_count(4000) == 1999)
end
Cmp.__lt = function(a, b) if b.v == 1500 then error("cmp boom") end return a.v < b.v end
local function lt_fail(n)
    local x = cmp_new(0)
    local c = 0
    for i = 1, n do
        if x < cmp_new(i) then
            c = c + 1
        end
    end
    return c
end
assert(lt_fail(1400) == 1400)
local lt_ok, lt_msg = pcall(lt_fail, 2000)
assert(not lt_ok and string.find(lt_msg, "cmp boom", 1, true))
Cmp.__lt = function(a, b) coroutine.yield(b.v) return a.v < b.v end
local lt_co = coroutine.wrap(function() return "end", lt_fail(1000) end)
local lt_sum = 0
for _ = 1, 1000 do
    lt_sum = lt_sum + lt_co()
end
local lt_tag, lt_total = lt_co()
assert(lt_sum == 500500 and lt_tag == "end" and lt_total == 1000)
Cmp.__lt = function(a, b)
    if b.v % 500 == 0 then
        collectgarbage()
    end
    return a.v < b.v
end
assert(lt_fail(3000) == 3000)
end

do
local function chain_run(step, change)
    local Root = {tag = function() return 1 end, pad1 = 1, pad2 = 2}
    Root.__index = Root
    local Mid = setmetatable({pad3 = 3}, Root)
    Mid.__index = Mid
    local Leaf = setmetatable({}, Mid)
    Leaf.__index = Leaf
    local objs = {setmetatable({a = 1}, Root), setmetatable({a = 1, b = 2, c = 3}, Leaf), setmetatable({}, Mid)}
    local got, want, missing = 0, 0, 0
    for i = 1, 6000 do
        if i == step then
            change(objs, Root, Mid, Leaf)
        end
        local o = objs[i % 3 + 1]
        got = got + o.tag()
        want = want + rawget({o.tag}, 1)()
        if o.none == nil then
            missing = missing + 1
        end
    end
    return got, want, missing
end
local function chain_two() return 2 end
local chain_changes = {
    {function() end, 6000, 6000},
    {function(objs) objs[2].tag = chain_two end, 7000, 6000},
    {function(_, Root) Root.tag = chain_two end, 9000, 6000},
    {function(_, _, Mid) Mid.tag = chain_two end, 8000, 6000},
    {function(_, _, _, Leaf) Leaf.tag = chain_two end, 7000, 6000},
    {function(_, Root) Root.__index = {tag = chain_two} end, 9000, 6000},
    {function(_, Root) Root.__index = function() return chain_two end end, 9000, 3000},
    {function(objs) setmetatable(objs[1], {__index = {tag = chain_two}}) end, 7000, 6000},
    {function(_, _, Mid) Mid.none = 1 end, 6000, 4000},
    {function(_, Root) Root.none = false end, 6000, 3000},
    {function(objs) for k = 1, 40 do objs[2]["x" .. k] = k end collectgarbage() end, 6000, 6000},
    {function(_, _, Mid) for k = 1, 40 do Mid["x" .. k] = k end Mid.x7 = nil collectgarbage() end, 6000, 6000},
}
for at = 1, #chain_changes do
    local case = chain_changes[at]
    local got, want, missing = chain_run(3001, case[1])
    assert(got == want and got == case[2] and missing == case[3], at)
end
end

print("ok")
