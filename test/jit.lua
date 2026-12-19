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

print("ok")
