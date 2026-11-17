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

print("ok")
