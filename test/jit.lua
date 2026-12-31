local sum = 0
for i = 1, 2000 do
    local p = {i, i * 2}
    sum = sum + p[1] + p[2]
end
assert(sum == 6003000)

do
    local function each(t, f)
        local n = 0
        for i = 1, #t do
            if f(t[i]) then
                n = n + 1
            end
        end
        return n
    end
    local list = {}
    for i = 1, 5000 do
        list[i] = i
    end
    local calls = 0
    local function counting(x)
        calls = calls + 1
        return x > 0
    end
    local function plain(x)
        return x < 0
    end
    for _ = 1, 50 do
        assert(each(list, counting) == 5000)
    end
    for _ = 1, 50 do
        assert(each(list, plain) == 0)
        assert(each(list, counting) == 5000)
    end
    assert(calls == 500000)
end

do
    local function same(a, b)
        return a == b and 1 / a == 1 / b or a ~= a and b ~= b
    end
    local list = {0.0, -0.0, 1 / 0, -1 / 0, 0 / 0, 5e-324, -5e-324, 1.5e-323, 2.2250738585072014e-308, 1.7976931348623157e308, 1, -7, 3, 2 ^ 53 + 2.0, 1 / 3}
    local two, quarter, big, tiny, least, three = 2, -0.25, 2.0 ^ 36, 2.0 ^ -1021, 2.0 ^ -1074, 3
    local one, vast = 1.0, 2.0 ^ 900
    for e = -40, 1000, 13 do
        list[#list + 1] = 1.2345678901234567 * 2.0 ^ e
        list[#list + 1] = -1.9999999999999998 * 2.0 ^ e
    end
    for _ = 1, 40 do
        for i = 1, #list do
            local x = list[i]
            assert(same(x / 2, x / two) and same(x / -0.25, x / quarter) and same(x / (2 ^ 36), x / big))
            assert(same(x / 4.4501477170144028e-308, x / tiny) and same(x / 5e-324, x / least) and same(x / 3, x / three))
            assert(same(x % 1.0, x % one) and same(x % (2.0 ^ 36), x % big) and same(-x % (2.0 ^ 36), -x % big) and same(x % (2.0 ^ 900), x % vast))
        end
    end
end

do
    local proto, other = {}, {}
    local names = {}
    for i = 1, 80 do
        local name = "method" .. i
        names[i] = name
        proto[name] = function(self, x) return self.base + x + i end
        other[name] = function(self, x) return self.base - x - i end
    end
    local meta, swapped = {__index = proto}, {__index = other}
    local function make(n)
        local obj = setmetatable({base = n, state = names[1]}, meta)
        for i = 1, n do
            obj["field" .. i] = i
        end
        return obj
    end
    function proto:step(x) return self[self.state](self, x) end
    other.step = proto.step
    local function twice(obj, x) return obj:step(x) + obj:method3(x) + obj[obj.state](obj, x) end
    local function change(obj, to)
        local a = obj:method3(1)
        setmetatable(obj, to)
        return a, obj:method3(1), obj[obj.state](obj, 1)
    end
    local function redirect(obj, to)
        local a = obj:method3(1)
        getmetatable(obj).__index = to
        return a, obj:method3(1), obj[obj.state](obj, 1)
    end
    local function own(obj, name, f)
        local a = obj[name](obj, 1)
        obj[name] = f
        local b = obj[name](obj, 1)
        obj[name] = nil
        return a, b, obj[name](obj, 1)
    end
    local function mine() return "mine" end
    local objs = {}
    for n = 0, 12 do
        objs[#objs + 1] = make(n)
    end
    for round = 1, 300 do
        for _, obj in ipairs(objs) do
            local n = obj.base
            local at = round % 80 + 1
            obj.state = names[at]
            assert(twice(obj, 2) == 3 * n + 2 * (2 + at) + 5)
            local a, b, c = change(obj, swapped)
            assert(a == n + 4 and b == n - 4 and c == n - 1 - at)
            a, b, c = change(obj, meta)
            assert(a == n - 4 and b == n + 4 and c == n + 1 + at)
            a, b, c = redirect(obj, other)
            assert(a == n + 4 and b == n - 4 and c == n - 1 - at)
            a, b, c = redirect(obj, proto)
            assert(a == n - 4 and b == n + 4 and c == n + 1 + at)
            a, b, c = own(obj, names[at], mine)
            assert(a == n + 1 + at and b == "mine" and c == a)
            obj.method3 = mine
            assert(obj:method3() == "mine")
            obj.method3 = nil
            assert(obj:method3(1) == n + 4 and obj.missing == nil and obj[names[at] .. "x"] == nil)
        end
    end
end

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
local Base = {}
Base.__index = Base
function Base.tag() return 1 end
local other_tag = function() return 2 end
local function twice_run(n, mode)
    local o = setmetatable({v = 0, w = 0}, Base)
    local proto = {tag = function() return 3 end}
    proto.__index = proto
    local s = 0
    for i = 1, n do
        local before = o.tag
        if mode == 1 and i % 2 == 0 then
            Base.tag = other_tag
        elseif mode == 2 and i % 2 == 0 then
            o.tag = other_tag
        elseif mode == 3 and i % 2 == 0 then
            setmetatable(o, proto)
        elseif mode == 4 and i % 2 == 0 then
            Base.__index = proto
        end
        s = s + before() * 10 + o.tag()
        Base.tag, Base.__index = before, Base
        o.tag = nil
        setmetatable(o, Base)
        o.v = o.v + 1
        o.w = o.w + o.v
        s = s + o.v - i
    end
    return s, o.w
end
for _ = 1, 3 do
    for mode = 0, 4 do
        local second = ({[0] = 1, 2, 2, 3, 3})[mode]
        local s, w = twice_run(3000, mode)
        assert(s == 3000 * 10 + 1500 + 1500 * second and w == 4501500, mode)
    end
end
local function shape_a(i) return {name = i, legs = 2, steps = 0} end
local function shape_b(i) local t = {steps = 0} t.x1 = 1 t.x2 = 2 t.x3 = 3 t.legs = 4 t.name = i return t end
local function shape_c(i) return {pad = i, steps = 0, other = 1, more = 2, legs = 6} end
local function step_of(self, n)
    self.steps = self.steps + n * self.legs
    return self.steps
end
local function shape_run(n)
    local objs = {shape_a(1), shape_b(2), shape_c(3)}
    local s = 0
    for i = 1, n do
        local o = objs[i % 3 + 1]
        s = s + step_of(o, 1) - o.steps + o.legs
        if i % 500 == 0 then
            o.steps = nil
            o.steps = 0.5
            assert(step_of(o, 0) == 0.5)
            o.steps = 0
        end
    end
    return s
end
for _ = 1, 3 do
    assert(shape_run(6000) == 24000)
end
local function cell_swap(n)
    local cur = {v = 1}
    local spare = {v = 100}
    local function read(t, swap)
        local a = t.v
        if swap then
            cur, spare = spare, cur
        end
        return a + t.v + cur.v
    end
    local s = 0
    for i = 1, n do
        s = s + read(cur, i % 2 == 0)
    end
    return s
end
for _ = 1, 3 do
    assert(cell_swap(4000) == 1000 * (1 * 3) + 1000 * (1 * 2 + 100) + 1000 * (100 * 3) + 1000 * (100 * 2 + 1))
end
local function self_replace(n)
    local count, kept = 0, 0
    local f
    local function second(x) kept = kept + x return kept end
    local function first(x)
        count = count + x
        if count % 100 == 0 then
            f = second
        end
        count = count + 0
        return count
    end
    f = first
    local s = 0
    for i = 1, n do
        s = s + f(1) * 0 + 1
        if f == second and i % 7 == 0 then
            f = first
        end
    end
    return s, count + kept
end
for _ = 1, 3 do
    local s, total = self_replace(5000)
    assert(s == 5000 and total == 5000)
end
local function upval_error(n)
    local sum = 0
    local function add(x)
        sum = sum + 1
        return sum + x.y
    end
    for i = 1, n do
        if i == n then
            add(nil)
        end
        add({y = i})
    end
end
local uok, umsg = pcall(upval_error, 3000)
assert(not uok and string.find(umsg, "attempt to index a nil value", 1, true), umsg)
local trace_depth = 0
local function traced(n)
    local hits = 0
    local function leaf(t)
        hits = hits + 1
        t.n = hits
        if hits == n then
            local _, lines = string.gsub(debug.traceback("x"), "\n", "")
            trace_depth = lines
        end
        return t.n
    end
    local t = {n = 0}
    for _ = 1, n do
        leaf(t)
    end
    return t.n
end
assert(traced(3000) == 3000)
local plain_depth = trace_depth
assert(traced(1) == 1 and trace_depth == plain_depth)
end

local function int_ops()
local function shifts(xs, ns)
    local h = 0
    for i = 1, #xs do
        for j = 1, #ns do
            local x, n = xs[i], ns[j]
            h = (h * 31 + (x << n)) ~ (x >> n)
            h = h * 7 + (1 << n) + (-1 >> n)
            n = x << n
            x = x >> (j & 63)
            h = h ~ n ~ x
            h = h + (h & 0xffffffff)
            x = x & 0xffffffff
            h = h ~ x
        end
    end
    return h
end
local shift_xs = {0, 1, -1, 12345, math.mininteger, math.maxinteger, 0xffffffff, 1 << 32}
local shift_ns = {0, 1, 31, 32, 63, 64, 65, 1000, -1, -31, -63, -64, -65, math.mininteger, math.maxinteger}
local function shift_slow(x, n)
    if n <= -64 or n >= 64 then
        return 0
    end
    for _ = 1, -n do
        x = (x // 2) & math.maxinteger
    end
    for _ = 1, n do
        x = x + x
    end
    return x
end
for i = 1, 40 do
    for a = 1, #shift_xs do
        for b = 1, #shift_ns do
            assert(shift_xs[a] << shift_ns[b] == shift_slow(shift_xs[a], shift_ns[b]))
        end
    end
end
local shift_first = shifts(shift_xs, shift_ns)
for _ = 1, 60 do
    assert(shifts(shift_xs, shift_ns) == shift_first)
end
local function picks(n, seed)
    local x = seed
    local lo, hi, clipped, over, under, swapped, last = math.maxinteger, math.mininteger, 0, 0, 0, 0, 0
    for i = 1, n do
        x = x * 16807 % 2147483647
        local v = x % 401 - 200
        if v < lo then lo = v end
        if v > hi then hi = v end
        local c = v
        if c > 100 then c = 100 end
        if -100 > c then c = -100 end
        clipped = clipped + c
        if v >= 50 then over = over + 1 end
        if v <= -50 then under = under - 3 end
        local a, b = v, i % 7
        if a < b then a = b end
        swapped = swapped + a
        if v == last then swapped = swapped + 5 end
        if v ~= 0 then last = v end
        swapped = swapped + math.abs(v) + math.max(v, last) - math.min(v, i)
    end
    return lo, hi, clipped, over, under, swapped, last
end
local function picks_check(n, seed)
    local x = seed
    local lo, hi, clipped, over, under, swapped, last = 200, -200, 0, 0, 0, 0, 0
    for i = 1, n do
        x = x * 16807 % 2147483647
        local v = x % 401 - 200
        local sorted = {v, lo, hi}
        table.sort(sorted)
        lo, hi = sorted[1], sorted[3]
        clipped = clipped + ({[true] = 100, [false] = ({[true] = -100, [false] = v})[v < -100]})[v > 100]
        over = over + ({[true] = 1, [false] = 0})[v >= 50]
        under = under - ({[true] = 3, [false] = 0})[v <= -50]
        swapped = swapped + ({[true] = i % 7, [false] = v})[v < i % 7] + ({[true] = 5, [false] = 0})[v == last]
        last = ({[true] = last, [false] = v})[v == 0]
        swapped = swapped + ({[true] = -v, [false] = v})[v < 0] + ({[true] = last, [false] = v})[v < last] - ({[true] = v, [false] = i})[v < i]
    end
    return lo, hi, clipped, over, under, swapped, last
end
for seed = 1, 5 do
    local got = {picks(5000, seed)}
    local want = {picks_check(5000, seed)}
    for i = 1, 7 do
        assert(got[i] == want[i], i)
    end
end
local function abs_edge(list)
    local s = 0
    for r = 1, 400 do
        for i = 1, #list do
            local v = list[i]
            v = math.abs(v)
            s = s ~ (v + r)
        end
    end
    return s
end
local abs_want = 0
for r = 1, 400 do
    abs_want = abs_want ~ (math.mininteger + r) ~ (5 + r) ~ (5 + r) ~ r ~ (math.maxinteger + r)
end
assert(abs_edge({math.mininteger, -5, 5, 0, math.maxinteger}) == abs_want)
local function mixed_index(t, n)
    local s = 0
    for i = 2, n - 1 do
        s = s + t[i - 1] * 3 + t[i + 1] - t[n - i + 1]
        if i == n // 2 then
            t[i] = 0.5
        end
    end
    return s
end
for _ = 1, 3 do
    local t = {}
    for i = 1, 2000 do
        t[i] = i
    end
    assert(mixed_index(t, 2000) == 5991002.0)
end
local function fold_loads(t, u, o, n)
    local s = 0
    for i = 2, n - 1 do
        local a, b = t[i - 1], t[i + 1]
        t[i] = a + 3
        local c = t[i]
        t[i + 1] = b - 1
        local d = t[i + 1]
        s = s + (a ~ b) * c - d
        local x = u[i]
        s = s + (x << 2 & 0xffffffff) + ((x << 1) + i) + (i - x)
        o.n = o.n + x
        s = s ~ (o.n - t[o.k])
        s = s + u[i] * u[u[i] % n + 1]
    end
    for i = n - 1, 2, -1 do
        s = s * 3 - t[i] + (t[i - 1] | t[i + 1])
    end
    return s
end
local function fold_floats(t, o, n)
    local s = 0.0
    for i = 2, n - 1 do
        local a = t[i]
        t[i] = a * 0.5 + t[i - 1] * t[i + 1]
        s = s + t[i] / o.d - a
        o.d = o.d + 0.25
        t[i] = i - t[i + 1]
    end
    return s
end
local function fold_loads_slow(t, u, o, n)
    local s = 0
    for i = 2, n - 1 do
        local a, b = rawget(t, i - 1), rawget(t, i + 1)
        rawset(t, i, a + 3)
        rawset(t, i + 1, b - 1)
        s = s + (a ~ b) * rawget(t, i) - rawget(t, i + 1)
        local x = rawget(u, i)
        s = s + (x * 4) % 4294967296 + x * 2 + i + i - x
        rawset(o, "n", rawget(o, "n") + x)
        s = s ~ (rawget(o, "n") - rawget(t, rawget(o, "k")))
        s = s + x * rawget(u, x % n + 1)
    end
    for i = n - 1, 2, -1 do
        s = s * 3 - rawget(t, i) + (rawget(t, i - 1) | rawget(t, i + 1))
    end
    return s
end
local function fold_floats_slow(t, o, n)
    local s = 0.0
    for i = 2, n - 1 do
        local a, b, c = rawget(t, i), rawget(t, i - 1), rawget(t, i + 1)
        local v = a * 0.5 + b * c
        s = s + v / rawget(o, "d") - a
        rawset(o, "d", rawget(o, "d") + 0.25)
        rawset(t, i, i - c)
    end
    return s
end
local function fold_input(n)
    local t, u, f = {}, {}, {}
    for i = 1, n do
        t[i] = i * 7 % 1000
        u[i] = i * 1000003 & 0xffffffff
        f[i] = i % 8 * 0.5
    end
    return t, u, f
end
for _ = 1, 3 do
    local t, u, f = fold_input(3000)
    local ts, _, fs = fold_input(3000)
    assert(fold_loads(t, u, {n = 1, k = 5}, 3000) == fold_loads_slow(ts, u, {n = 1, k = 5}, 3000))
    assert(fold_floats(f, {d = 1.0}, 3000) == fold_floats_slow(fs, {d = 1.0}, 3000))
    for i = 1, 3000 do
        assert(t[i] == ts[i] and f[i] == fs[i], i)
    end
end
local function select_ops(t, u, o, n, by)
    local s, r = 0, 0
    for i = 1, n do
        local x = u[i]
        t[i] = t[i] + x
        t[i] = 7 - t[i]
        t[i] = t[i] ~ 0x55
        t[i] = t[i] - by
        t[i] = by - t[i]
        t[i] = t[i] & 0xffff
        o.n = o.n + i
        o.m = o.m - x
        o.n = o.n | 1
        s = s + (x & 0xff) + (~x & by) + (x >> (by & 15)) + (x << (i & 7))
        s = s + i % 3 + i // 3 + i % 5 + i // 7 + i % 9 + i // 641 + i % 1000 + i // 65537
        s = s + (x & 0xffff) % 641 + (x & 0xffffff) // 9
        if t[i] < x then
            r = r + 1
        end
        if x < t[i] then
            r = r + 2
        end
        if t[i] == 12 then
            r = r + 4
        end
        local a = x & 0xffffffff
        r = r + (((a >> 7 | a << 25) ~ (a >> 18 | a << 14)) & 0xffffffff)
    end
    return s, r
end
local function select_slow(t, u, o, n, by)
    local s, r = 0, 0
    for i = 1, n do
        local x = rawget(u, i)
        local v = rawget(t, i) + x
        v = by - (((7 - v) ~ 0x55) - by)
        rawset(t, i, v % 65536)
        rawset(o, "n", rawget(o, "n") + i)
        rawset(o, "m", rawget(o, "m") - x)
        if rawget(o, "n") % 2 == 0 then
            rawset(o, "n", rawget(o, "n") + 1)
        end
        s = s + x % 256 + (by - (x & by)) + x // (1 << (by & 15)) + x * (1 << (i & 7))
        for _, d in ipairs({3, 5, 9, 1000}) do
            s = s + math.fmod(i, d)
        end
        for _, d in ipairs({3, 7, 641, 65537}) do
            s = s + (i - math.fmod(i, d)) // d
        end
        s = s + math.fmod(x % 65536, 641) + (x % 16777216 - math.fmod(x % 16777216, 9)) // 9
        v = rawget(t, i)
        r = r + ({[true] = 1, [false] = 0})[v < x] + ({[true] = 2, [false] = 0})[x < v] + ({[true] = 4, [false] = 0})[v == 12]
        local a, b = x // 128 + x % 128 * (1 << 25), x // 262144 + x % 262144 * (1 << 14)
        r = r + (a ~ b)
    end
    return s, r
end
for _, by in ipairs({5, 13, 200, 4095}) do
    local t, u = fold_input(3000)
    local ts = fold_input(3000)
    local o, os = {n = 1, m = 2}, {n = 1, m = 2}
    for _ = 1, 2 do
        local s, r = select_ops(t, u, o, 3000, by)
        local sw, rw = select_slow(ts, u, os, 3000, by)
        assert(s == sw and r == rw and o.n == os.n and o.m == os.m)
    end
    for i = 1, 3000 do
        assert(t[i] == ts[i], i)
    end
end
local function memory(t, o, n)
    local s = 0
    for i = 2, n - 1 do
        local before = t[i]
        if before % 3 == 0 then
            t[i] = before + 1
            o.k = o.k + i
        elseif before % 3 == 1 then
            t[i - 1] = before - 1
        else
            o.m = o.k
        end
        s = s + t[i] * 3 + t[i - 1] - o.k + o.m
        for j = 1, 3 do
            t[j] = t[j] + (s & 7)
            o.m = o.m + j
            s = s ~ t[4 - j]
        end
        s = s + t[1] + o.m
        local op, a, b = i % 5, t[i + 1] % 50 + 1, t[i] % 50 + 1
        if op == 0 then
            s = s + t[a] * t[b]
        elseif op == 1 then
            t[a] = t[b] + 1
            s = s + t[a]
        elseif op == 2 then
            t[a] = t[b]
            t[b] = t[a] + 2
            s = s - t[a]
        end
        o.k = i
        s = s + o.k
        t[i] = s % 1000
    end
    return s
end
local function memory_slow(t, o, n)
    local function add(k, v)
        rawset(o, k, rawget(o, k) + v)
    end
    local s = 0
    for i = 2, n - 1 do
        local before = rawget(t, i)
        if before % 3 == 0 then
            rawset(t, i, before + 1)
            add("k", i)
        elseif before % 3 == 1 then
            rawset(t, i - 1, before - 1)
        else
            rawset(o, "m", rawget(o, "k"))
        end
        s = s + rawget(t, i) * 3 + rawget(t, i - 1) - rawget(o, "k") + rawget(o, "m")
        for j = 1, 3 do
            rawset(t, j, rawget(t, j) + (s & 7))
            add("m", j)
            s = s ~ rawget(t, 4 - j)
        end
        s = s + rawget(t, 1) + rawget(o, "m")
        local op, a, b = i % 5, rawget(t, i + 1) % 50 + 1, rawget(t, i) % 50 + 1
        if op == 0 then
            s = s + rawget(t, a) * rawget(t, b)
        elseif op == 1 then
            rawset(t, a, rawget(t, b) + 1)
            s = s + rawget(t, a)
        elseif op == 2 then
            rawset(t, a, rawget(t, b))
            rawset(t, b, rawget(t, a) + 2)
            s = s - rawget(t, a)
        end
        rawset(o, "k", i)
        s = s + i
        rawset(t, i, s % 1000)
    end
    return s
end
for _ = 1, 4 do
    local t, ts = fold_input(4000), fold_input(4000)
    local o, os = {k = 1, m = 2}, {k = 1, m = 2}
    assert(memory(t, o, 4000) == memory_slow(ts, os, 4000))
    assert(o.k == os.k and o.m == os.m)
    for i = 1, 4000 do
        assert(t[i] == ts[i], i)
    end
end
local function lanes(y, x, z, a, n)
    for i = 1, n do
        y[i] = y[i] + a * x[i]
    end
    for i = 1, n do
        z[i] = (x[i] - y[i]) * 0.5 / (a + 2.0) - z[i] * a
    end
    for i = 2, n do
        x[i] = x[i] * 0.25 + y[i - 1]
        y[i] = z[i] - x[i]
    end
    for i = 2, n do
        y[i] = y[i - 1] * 0.5 + x[i]
    end
    for i = 1, n - 1 do
        z[i] = z[i + 1] + a
    end
end
local function lanes_slow(y, x, z, a, n)
    for i = 1, n do
        rawset(y, i, rawget(y, i) + a * rawget(x, i))
    end
    for i = 1, n do
        rawset(z, i, (rawget(x, i) - rawget(y, i)) * 0.5 / (a + 2.0) - rawget(z, i) * a)
    end
    for i = 2, n do
        rawset(x, i, rawget(x, i) * 0.25 + rawget(y, i - 1))
        rawset(y, i, rawget(z, i) - rawget(x, i))
    end
    for i = 2, n do
        rawset(y, i, rawget(y, i - 1) * 0.5 + rawget(x, i))
    end
    for i = 1, n - 1 do
        rawset(z, i, rawget(z, i + 1) + a)
    end
end
local function lanes_input(n)
    local y, x, z = {}, {}, {}
    for i = 1, n do
        y[i], x[i], z[i] = i % 13 * 0.5, i % 7 - 3.25, 1.0 / i
    end
    return y, x, z
end
for _, n in ipairs({3000, 40, 41, 42, 43, 1, 2, 3, 4, 5, 6, 7, 8, 9, 3000}) do
    local y, x, z = lanes_input(n)
    local ys, xs, zs = lanes_input(n)
    for round = 1, 12 do
        lanes(y, x, z, 0.375, n)
        lanes_slow(ys, xs, zs, 0.375, n)
    end
    lanes(y, y, z, 0.125, n)
    lanes_slow(ys, ys, zs, 0.125, n)
    lanes(y, x, x, 0.125, n)
    lanes_slow(ys, xs, xs, 0.125, n)
    for i = 1, n do
        assert(y[i] == ys[i] and x[i] == xs[i] and z[i] == zs[i], i)
    end
end
local function int_lanes(y, x, z, w, n, k)
    local hits, misses, sum, total, same = 0, 0, 5, 0, 0
    for i = w + 1, n - w do
        local a, b = x[i - w], x[i + w]
        local g = math.abs(a - 2 * b) + (~a & 0xff) - (-b)
        if g > k then
            g = k
        end
        if g ~= a then
            hits = hits + 1
        end
        if a <= b then
            misses = misses + k
        end
        y[i] = g
        sum = sum + g
    end
    for i = 1, n do
        z[i] = z[i] - y[i]
        z[i] = k - z[i]
        total = total + (z[i] >> 3 ~ z[i] << 5 | 1)
        if z[i] == y[i] then
            same = same + 1
        end
    end
    for i = 1, n do
        y[i] = y[i] ~ math.min(x[i], z[i])
    end
    for i = 1, n do
        x[i] = 7
    end
    return hits, misses, sum, total, same
end
local function int_lanes_slow(y, x, z, w, n, k)
    local hits, misses, sum, total, same = 0, 0, 5, 0, 0
    local one = {[true] = 1, [false] = 0}
    for i = w + 1, n - w do
        local a, b = rawget(x, i - w), rawget(x, i + w)
        local d = a - b - b
        local g = d * (1 - 2 * one[d < 0]) + 255 - (a & 255) + b
        g = g * one[g <= k] + k * one[g > k]
        hits = hits + one[g ~= a]
        misses = misses + k * one[a <= b]
        rawset(y, i, g)
        sum = sum + g
    end
    for i = 1, n do
        local v = k - (rawget(z, i) - rawget(y, i))
        rawset(z, i, v)
        total = total + ((v >> 3) ~ (v * 32) | 1)
        same = same + one[v == rawget(y, i)]
    end
    for i = 1, n do
        local a, b = rawget(x, i), rawget(z, i)
        rawset(y, i, rawget(y, i) ~ (a * one[a < b] + b * one[a >= b]))
    end
    for i = 1, n do
        rawset(x, i, 7)
    end
    return hits, misses, sum, total, same
end
for round = 1, 24 do
    local n = ({3000, 2999, 20, 21, 22, 23, 24, 7})[round % 8 + 1]
    local y, x, z, ys, xs, zs = {}, {}, {}, {}, {}, {}
    for i = 1, n do
        y[i], x[i], z[i] = i, i * 7919 % 601 - 300, i * i - 5000
        ys[i], xs[i], zs[i] = y[i], x[i], z[i]
    end
    if round % 3 == 0 then
        z, zs = y, ys
    elseif round % 5 == 0 then
        x, xs = y, ys
    end
    for _, k in ipairs({255, -3}) do
        local got = {int_lanes(y, x, z, 3, n, k)}
        local want = {int_lanes_slow(ys, xs, zs, 3, n, k)}
        for i = 1, 5 do
            assert(got[i] == want[i], i)
        end
        for i = 1, n do
            assert(y[i] == ys[i] and x[i] == xs[i] and z[i] == zs[i], i)
        end
    end
end
local bias = 3
local function leaf(a, b)
    if a > b then
        return a - b
    end
    return b - a + bias
end
local function middle(t, i, spare)
    local s = leaf(t[i], i)
    if spare then
        s = s + 1000
    end
    for j = 1, 3 do
        s = s + leaf(s, t[j])
        if s > 100000 then
            break
        end
    end
    return s, i, "extra"
end
local function store(t, i, v)
    t[i] = v
end
local function call_run(t, n, call)
    local s, last = 0, 0
    for i = 1, n do
        local a, b, c, d = call(t, i)
        local _ = leaf(1.5, i)
        store(t, i, (a + b) % 997)
        s = s + a * 3 - b + #c
        last = d
        s = s + (call(t, i, true))
    end
    return s, last
end
local function call_want(t, n)
    local s = 0
    local function plain(t, i, more)
        local s = rawget(t, i)
        s = math.max(s, i) - math.min(s, i) + (s > i and 0 or bias) + more
        for j = 1, 3 do
            local v = rawget(t, j)
            s = s + (s > v and s - v or v - s + bias)
            if s > 100000 then
                break
            end
        end
        return s
    end
    for i = 1, n do
        local a = plain(t, i, 0)
        rawset(t, i, (a + i) % 997)
        s = s + a * 3 - i + 5
        s = s + plain(t, i, 1000)
    end
    return s
end
for round = 1, 4 do
    local t, ts = fold_input(3000), fold_input(3000)
    bias = round
    local s, last = call_run(t, 3000, middle)
    assert(s == call_want(ts, 3000) and last == nil)
    for i = 1, 3000 do
        assert(t[i] == ts[i], i)
    end
end
do
    local t = fold_input(3000)
    t[2500] = "x"
    for _ = 1, 3 do
        local ok, msg = xpcall(call_run, debug.traceback, t, 3000, middle)
        local where = ":" .. (debug.getinfo(leaf, "S").linedefined + 1) .. ": attempt to compare"
        assert(not ok and msg:find(where, 1, true), msg)
        local _, depth = msg:gsub("\n", "")
        assert(msg:find("in upvalue 'leaf'", 1, true) and msg:find("in local 'call'", 1, true) and msg:find("in function <", 1, true) and depth >= 5, msg)
    end
    local swap = {middle = middle}
    local function swapping(t, i, spare)
        if i == 2000 then
            swap.middle = function(_, k)
                collectgarbage()
                return k, 1, "zz", 9
            end
        end
        return swap.middle(t, i, spare)
    end
    t = fold_input(3000)
    local _, last = call_run(t, 3000, swapping)
    assert(last == 9)
    local function deep(n, t)
        if n == 0 then
            local ok, err = pcall(call_run, t, 400, middle)
            return ok or err
        end
        return (deep(n - 1, t))
    end
    for depth = 1, 60 do
        assert(deep(depth * 500, fold_input(400)) == true)
    end
end
local function shift_loop(s, p, n, rounds)
    local laps = 0
    for _ = 1, rounds do
        for i = 3, n do
            local sx = s[i]
            if sx ~= 1 then
                s[i] = sx - 1
                break
            end
            if i == n then
                laps = laps + 1
                break
            end
            s[i] = i
            local t = p[1]
            for j = 1, i do
                p[j] = p[j + 1]
            end
            p[i + 1] = t
        end
        for i = 1, n do
            for j = i + 1, n do
                laps = laps + (p[i] ~ p[j]) & 1
            end
        end
    end
    return laps
end
local function shift_slow(s, p, n, rounds)
    local laps = 0
    for _ = 1, rounds do
        for i = 3, n do
            local sx = rawget(s, i)
            if sx ~= 1 then
                rawset(s, i, sx - 1)
                break
            end
            if i == n then
                laps = laps + 1
                break
            end
            rawset(s, i, i)
            table.insert(p, i + 1, table.remove(p, 1))
        end
        for i = 1, n do
            for j = i + 1, n do
                laps = laps + (rawget(p, i) ~ rawget(p, j)) & 1
            end
        end
    end
    return laps
end
do
    local s, p, ss, sp = {}, {}, {}, {}
    for i = 1, 7 do
        s[i], p[i], ss[i], sp[i] = i, i, i, i
    end
    assert(shift_loop(s, p, 7, 20000) == shift_slow(ss, sp, 7, 20000))
    assert(table.concat(p, " ") == table.concat(sp, " ") and table.concat(s, " ") == table.concat(ss, " "))
end
local function grow_loop(out, n, seed)
    local o = 0
    for i = 1, n do
        for j = 1, i & 3 do
            o = o + 1
            out[o] = i * j + seed
        end
    end
    return o
end
do
    local out = {}
    for round = 1, 12 do
        local n = grow_loop(out, 3000 * (round + 1) // 2, round)
        assert(#out == n, n)
        local o = 0
        for i = 1, 3000 * (round + 1) // 2 do
            for j = 1, i & 3 do
                o = o + 1
                assert(rawget(out, o) == i * j + round, o)
            end
        end
    end
end
local function push_loop(a, b, f, n)
    local s = 0
    for i = 1, n do
        a[#a + 1] = i * 3
        s = s + b[#b] + b[(i >> 1) + 1]
        f[i] = i / 4
        s = s + #a + f[(i + 1) // 2] * 4
        b[(i & 7) + 1] = s & 0xff
    end
    return s
end
local function push_slow(a, b, f, n)
    local s = 0
    for i = 1, n do
        rawset(a, rawlen(a) + 1, i * 3)
        s = s + rawget(b, rawlen(b)) + rawget(b, (i >> 1) + 1)
        rawset(f, i, i / 4)
        s = s + rawlen(a) + rawget(f, (i + 1) // 2) * 4
        rawset(b, (i & 7) + 1, s & 0xff)
    end
    return s
end
for round = 1, 8 do
    local n = 700 * round
    local a, f, sa, sf = fold_input(4), {}, fold_input(4), {}
    assert(push_loop(a, a, f, n) == push_slow(sa, sa, sf, n), round)
    assert(#a == #sa and #f == n)
    for i = 1, #a do
        assert(a[i] == rawget(sa, i), i)
    end
    local other, slow_other = fold_input(8000), fold_input(8000)
    a, f, sa, sf = {}, {}, {}, {}
    assert(push_loop(a, other, f, n) == push_slow(sa, slow_other, sf, n), round)
    assert(#a == n and a[n] == n * 3)
end
do
    local function fill(t, from, to)
        for i = from, to do
            t[i] = i + 1
        end
    end
    for _ = 1, 20 do
        local t = {}
        fill(t, 1, 900)
        assert(#t == 900 and t[900] == 901)
    end
    for hole = 1, 10 do
        local t = {}
        t[500] = -1
        t[900 + hole] = -2
        fill(t, 1, 499)
        assert(#t >= 499 and t[500] == -1)
        fill(t, 501, 890)
        assert(t[500] == -1 and t[890] == 891 and t[900 + hole] == -2)
    end
    local log = 0
    local t = {}
    fill(t, 1, 600)
    setmetatable(t, {__newindex = function(self, k, v)
        log = log + 1
        rawset(self, k, v)
    end})
    fill(t, 1, 900)
    assert(log == 300 and #t == 900)
    local ro = setmetatable({}, {__newindex = function() log = log + 1 end})
    fill(ro, 1, 50)
    assert(log == 350 and next(ro) == nil)
end
local function heap_sink(heap, size, item)
    local at = 1
    while true do
        local child = at * 2
        if child > size then
            break
        end
        local below = heap[child]
        if child < size and heap[child + 1] < below then
            child = child + 1
            below = heap[child]
        end
        if item <= below then
            break
        end
        heap[at] = below
        at = child
    end
    heap[at] = item
end
local function best_of(t, n)
    local best, where, worst = t[1], 1, t[1]
    for i = 2, n do
        local v = t[i]
        if v > best then
            best, where = v, i
        end
        if v < worst then
            worst = v
        end
    end
    return best, where, worst
end
for round = 1, 6 do
    local n = 500 * round
    local heap, want = fold_input(n), fold_input(n)
    heap[n // 2] = heap[n // 3]
    want[n // 2] = want[n // 3]
    table.sort(want)
    local best, where, worst = best_of(heap, n)
    assert(best == want[n] and worst == want[1] and heap[where] == best)
    for i = 1, where - 1 do
        assert(heap[i] < best)
    end
    for i = n // 2, 1, -1 do
        local sub = {}
        local item = heap[i]
        local at = i
        while at * 2 <= n do
            local child = at * 2
            if child < n and rawget(heap, child + 1) < rawget(heap, child) then
                child = child + 1
            end
            if item <= rawget(heap, child) then
                break
            end
            heap[at] = heap[child]
            at = child
        end
        heap[at] = item
    end
    for i = 1, n do
        assert(heap[1] == want[i], i)
        local size = n - i
        if size > 0 then
            heap_sink(heap, size, heap[size + 1])
        end
    end
end
do
    local P = {}
    P.__index = P
    local function point(x, y)
        return setmetatable({ x = x, y = y }, P)
    end
    P.__add = function(a, b)
        return point(a.x + b.x, a.y + b.y)
    end
    P.__mul = function(a, k)
        return point(a.x * k, a.y * k)
    end
    P.__unm = function(a)
        return point(-a.x, -a.y)
    end

    local function run(n, from, step)
        local at = from
        for i = 1, n do
            at = at + step * 2
            if at.x > 1000 then
                at = -at
            end
        end
        return at
    end
    local from, step = point(0, 1), point(1, 0)
    local want_x = 0
    for i = 1, 200000 do
        want_x = want_x + 2
        if want_x > 1000 then
            want_x = -want_x
        end
    end
    local got = run(200000, from, step)
    assert(got.x == want_x and math.abs(got.y) == 1 and getmetatable(got) == P)
    assert(from.x == 0 and from.y == 1 and step.x == 1)
    assert(run(0, from, step) == from)

    local function keep(n, from)
        local a, b = from, from
        for i = 1, n do
            if i % 50000 == 0 then
                a = a + a
                b = a
            end
        end
        return a, b
    end
    local a, b = keep(49999, from)
    assert(rawequal(a, from) and rawequal(b, from))
    a, b = keep(200000, from)
    assert(rawequal(a, b) and not rawequal(a, from) and a.y == 16)

    local function alias(n, from)
        local a = from
        local b = from
        for i = 1, n do
            a = a + from
            b = a
            b.y = b.y + 1
        end
        return a, b
    end
    a, b = alias(100000, point(1, 0))
    assert(rawequal(a, b) and a.x == 100001 and a.y == 100000)

    local function split(n, from)
        local a, b = from, from
        for i = 1, n do
            local c = a + from
            if i % 2 == 0 then
                a, b = c, c
            else
                a, b = c, -c
            end
        end
        return a, b
    end
    a, b = split(100000, point(1, 2))
    assert(rawequal(a, b) and a.x == 100001 and a.y == 200002)
    a, b = split(100001, point(1, 2))
    assert(not rawequal(a, b) and b.x == -100002)

    local seen = {}
    local function escape(n, from)
        local at = from
        for i = 1, n do
            at = at + from
            if i % 10000 == 0 then
                seen[#seen + 1] = at
            end
        end
        return at
    end
    a = escape(100000, point(1, 0))
    assert(#seen == 10 and seen[1].x == 10001 and rawequal(seen[10], a))
    for i = 1, 9 do
        assert(seen[i].x == i * 10000 + 1 and not rawequal(seen[i], seen[i + 1]))
    end

    local function widen(n, from, step)
        local at = from
        for i = 1, n do
            at = at + step
            if i == n // 2 then
                at = at * 0.5
            end
        end
        return at
    end
    a = widen(100000, point(0, 0), point(1, 1))
    assert(a.x == 75000.0 and math.type(a.x) == "float")

    local function fail(n, from, bad)
        local at = from
        for i = 1, n do
            local by = from
            if i == n then
                by = bad
            end
            at = at + by
        end
        return at
    end
    local ok, err = pcall(fail, 100000, point(1, 1), 5)
    assert(not ok and err:find("index", 1, true))
    ok, err = pcall(fail, 100000, point(1, 1), point("z", 1))
    assert(not ok and err:find("attempt to add", 1, true))

    local function swapped(n, from)
        local at = from
        for i = 1, n do
            at = at + from
            if i == n // 2 then
                P.__add = function(p, q)
                    return point(p.x + 10 * q.x, p.y)
                end
            end
        end
        return at
    end
    local old = P.__add
    a = swapped(100000, point(1, 0))
    assert(a.x == 1 + 50000 + 500000)
    P.__add = old

    local closed = 0
    local G = { __gc = function() closed = closed + 1 end }
    local function finals(n)
        local last
        for i = 1, n do
            last = setmetatable({ v = i }, G)
        end
        return last.v
    end
    assert(finals(20000) == 20000)
    collectgarbage()
    collectgarbage()
    assert(closed == 20000)

    local co = coroutine.wrap(function()
        local at = point(0, 0)
        while true do
            for i = 1, 5000 do
                at = at + step
            end
            coroutine.yield(at.x)
        end
    end)
    for i = 1, 20 do
        assert(co() == i * 5000)
    end

    local function nested(n, from)
        local total = 0
        for i = 1, n do
            local at = from
            for k = 1, 5 do
                at = at + from
            end
            total = total + at.x
        end
        return total
    end
    assert(nested(50000, point(1, 0)) == 300000)
end

local function churn_loop(t, keys, n)
    local hits, misses = 0, 0
    for i = 1, n do
        local k = keys[i % #keys + 1]
        local v = t[k]
        if v then
            hits = hits + v
            t[k] = nil
        else
            misses = misses + 1
            t[k] = 1
        end
    end
    return hits, misses
end

do
    local sets = {
        { "a", "b", "c" },
        { 1000, -5, 1 << 40 },
        { 1.5, -0.25, 1e300 },
    }
    for _, keys in ipairs(sets) do
        local hits, misses = churn_loop({}, keys, 60000)
        assert(hits == 30000 and misses == 30000)
        local back = setmetatable({}, { __index = function() return 2 end })
        hits, misses = churn_loop(back, keys, 60000)
        assert(hits == 120000 and misses == 0)
    end
    local t = { [1.5] = 0, [1000] = 0 }
    local k, j = 1.5, 1000
    for i = 1, 60000 do
        t[k] = i
        t[j] = "s" .. i % 3
        t[k] = { i }
    end
    collectgarbage()
    assert(t[1.5][1] == 60000 and t[1000] == "s0")
end

local function inherit_loop(objs, n)
    local zeros, falses, nils = 0, 0, 0
    for i = 1, n do
        local o = objs[i % #objs + 1]
        if o.level == 0 then
            zeros = zeros + 1
        end
        if o.flag == false then
            falses = falses + 1
        end
        if o.level == nil then
            nils = nils + 1
        end
    end
    return zeros, falses, nils
end

do
    local base = { __index = { level = 0, flag = false } }
    local none = { __index = {} }
    local all = {}
    local some = {}
    for i = 1, 4 do
        all[i] = setmetatable({}, base)
        some[i] = setmetatable({}, base)
    end
    some[3] = setmetatable({}, none)
    local z, f, m = inherit_loop(all, 400000)
    assert(z == 400000 and f == 400000 and m == 0)
    z, f, m = inherit_loop(some, 400000)
    assert(z == 300000 and f == 300000 and m == 100000)
    base.__index.level = 5
    z, f, m = inherit_loop(all, 400000)
    assert(z == 0 and f == 400000 and m == 0)
    base.__index = nil
    z, f, m = inherit_loop(all, 400000)
    assert(z == 0 and f == 0 and m == 400000)
end

local function method_loop(objs, n)
    local total = 0
    for i = 1, n do
        local o = objs[i % #objs + 1]
        total = total + o:step(i % 3)
        if o.extra then
            total = total + o:extra()
        end
    end
    return total
end

do
    local A = {}
    A.__index = A
    local B = setmetatable({}, { __index = A })
    B.__index = B
    function A:step(k)
        self.n = self.n + k
        return 1
    end
    function B:step(k)
        self.n = self.n - k
        return 2
    end
    function B:extra()
        return 10
    end
    local objs = {}
    for i = 1, 4 do
        if i % 2 == 0 then
            objs[i] = setmetatable({ n = 0 }, A)
        else
            objs[i] = setmetatable({ pad = 1, n = 0 }, B)
        end
    end
    assert(method_loop(objs, 300000) == 150000 * 1 + 150000 * 12)
    local sum = objs[1].n + objs[3].n
    local want = 0
    for i = 1, 300000 do
        if i % 2 == 0 then
            want = want - i % 3
        end
    end
    assert(sum == want)
    function A:step(k)
        return 100
    end
    assert(method_loop(objs, 300000) == 150000 * 100 + 150000 * 12)
    B.extra = nil
    assert(method_loop(objs, 300000) == 150000 * 100 + 150000 * 2)
end

do
    local seen = 0
    local other = 1
    local function bump(k)
        seen = seen + k
        return seen
    end
    local last = 0
    for i = 1, 400000 do
        last = bump(i % 2)
        if i == 300000 then
            seen = seen + 0.5
        end
    end
    assert(seen == 200000.5 and last == 200000.5 and math.type(seen) == "float")
    local function flip(k)
        if k % 100000 == 0 then
            other = "s"
        else
            other = k
        end
    end
    local strings = 0
    for i = 1, 400000 do
        flip(i)
        if other == "s" then
            strings = strings + 1
        end
    end
    assert(strings == 4 and other == "s")
end

local function wrap_loop(from, stop, cap)
    local i, n = from, 0
    while true do
        n = n + 1
        if i == stop or n == cap then
            break
        end
        i = i + 1
        if i > stop then
            break
        end
    end
    return n, i
end
for _ = 1, 4 do
    local n, i = wrap_loop(1, 5000, 9000)
    assert(n == 5000 and i == 5000)
    n, i = wrap_loop(math.maxinteger - 3000, math.mininteger + 3000, 9000)
    assert(n == 1 and i == math.maxinteger - 2999)
    n, i = wrap_loop(math.mininteger, math.maxinteger, 9000)
    assert(n == 9000 and i == math.mininteger + 8999)
end
end
int_ops()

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

(function()
local V = {}
V.__index = V
local function vec(x, y, z)
    return {x = x, y = y, z = z}
end
local function solid(x, y, z)
    return setmetatable({x = x, y = y, z = z}, V)
end
V.__add = function(a, b)
    return solid(a.x + b.x, a.y + b.y, a.z + b.z)
end
local function cross(a, b)
    return vec(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x)
end
local kept = {}
local function three_run(n)
    local s = 0
    local acc = solid(0, 0, 0)
    local step = solid(1, 2, 3)
    for i = 1, n do
        local a, b = vec(i, 1, 2), vec(3, i, 4)
        local c = cross(a, b)
        s = s + c.x + c.y + c.z
        acc = acc + step
        local same = a
        same.y = same.y + 1
        assert(a.y == 2 and rawequal(a, same))
        if i % 100 == 0 then
            kept[#kept + 1] = c
            c.w = i
            c.v = "v" .. i
        end
        local hole = {x = i, y = nil, z = 4}
        assert(hole.y == nil and hole.z == 4)
        if i % 1000 == 0 then
            collectgarbage()
        end
    end
    return s, acc
end
for round = 1, 3 do
    kept = {}
    local s, acc = three_run(3000)
    local want = 0
    for i = 1, 3000 do
        want = want + (4 - 2 * i) + (6 - 4 * i) + (i * i - 3)
    end
    assert(s == want and acc.x == 3000 and acc.y == 6000 and acc.z == 9000 and getmetatable(acc) == V)
    collectgarbage()
    for k = 1, #kept do
        local c, i = kept[k], k * 100
        assert(c.x == 4 - 2 * i and c.y == 6 - 4 * i and c.z == i * i - 3 and c.w == i and c.v == "v" .. i)
        local count = 0
        for _ in pairs(c) do
            count = count + 1
        end
        assert(count == 5)
    end
end
end)()

do
local even, odd
function even(n, s)
    if n == 0 then
        return s
    end
    return odd(n - 1, s + 1)
end
function odd(n, s)
    if n == 0 then
        return -s
    end
    return even(n - 1, s + 2)
end
local function tail_run(count, depth)
    local total = 0
    for i = 1, count do
        total = total + even(i % depth + depth, 0)
    end
    return total
end
local function tail_want(count, depth)
    local want = 0
    for i = 1, count do
        local n = i % depth + depth
        if n % 2 == 0 then
            want = want + n // 2 * 3
        else
            want = want - (n // 2 * 3 + 1)
        end
    end
    return want
end
assert(tail_run(3000, 1000) == tail_want(3000, 1000))
assert(tail_run(20000, 7) == tail_want(20000, 7))
local function counter(by)
    local step
    function step(n, s, next)
        if n == 0 then
            return s
        end
        return next(n - 1, s + by, next)
    end
    return step
end
local one, ten = counter(1), counter(10)
local function chain_run(count, first, next)
    local total = 0
    for i = 1, count do
        total = total + first(20, 0, next)
    end
    return total
end
assert(chain_run(3000, one, one) == 3000 * 20)
assert(chain_run(3000, one, ten) == 3000 * (1 + 19 * 10))
assert(chain_run(3000, ten, one) == 3000 * (10 + 19))
end

do
local function ref_swap(slots, spare, box, passes)
    for pass = 1, passes do
        for i = 1, 64 do
            local slot = slots[i]
            local old = slot.link
            slot.link = spare[i]
            spare[i] = old
            box.held = slot.link
            box.total = box.total + slot.link.n
        end
    end
end
local function ref_fill(from)
    local list = {}
    for i = 1, 64 do
        list[i] = {n = from + i}
    end
    return list
end
local function ref_store(count)
    local slots, box = ref_fill(0), {held = {n = 0}, name = "none", total = 0}
    for i = 1, 64 do
        slots[i].link = {n = i}
    end
    ref_swap(slots, ref_fill(0), box, 400)
    for i = 1, 5 do
        collectgarbage()
    end
    for round = 1, count do
        ref_swap(slots, ref_fill(round * 100), box, 3)
        collectgarbage("step")
        local junk = {}
        for i = 1, 4000 do
            junk[i] = {n = -i}
        end
        for i = 1, 64 do
            assert(slots[i].link.n == round * 100 + i)
        end
        assert(box.held == slots[64].link)
        junk = nil
        for i = 1, 5 do
            collectgarbage()
        end
    end
    return box
end
local box = ref_store(6)
assert(box.held.n == 664 and box.name == "none")
local function swap_index(count)
    local a, b = {v = 1}, {v = 2}
    local meta = {__index = a}
    local o = setmetatable({}, meta)
    local s = 0
    for i = 1, count do
        local next = b
        if i % 2 == 0 then
            next = a
        end
        meta.__index = next
        s = s + o.v
    end
    return s
end
assert(swap_index(4000) == 6000)
end

do
local function crowd_get(list, n, odd)
    local a, b, c, d, e, f, g, h, j, k, l = 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11
    local s = 0
    for i = 1, n do
        if i == n - 50 then
            list[1].tag = odd
        end
        local o = list[i % #list + 1]
        a, b, c, d = a + i, b ~ i, c + 3, d - i
        e, f, g, h = e + 5, f ~ a, g + b, h - 1
        j, k, l = j + c, k ~ d, l + 7
        if o.tag then
            s = s + 1
        end
        s = s + o.v
    end
    return s, a, b, c, d, e, f, g, h, j, k, l
end
local function crowd_slow(list, n, odd)
    local a, b, c, d, e, f, g, h, j, k, l = 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11
    local s = 0
    for i = 1, n do
        if i == n - 50 then
            rawset(list[1], "tag", odd)
        end
        a, b, c, d = a + i, b ~ i, c + 3, d - i
        e, f, g, h = e + 5, f ~ a, g + b, h - 1
        j, k, l = j + c, k ~ d, l + 7
        local o = rawget(list, i % #list + 1)
        if rawget(o, "tag") then
            s = s + 1
        end
        s = s + rawget(o, "v")
    end
    return s, a, b, c, d, e, f, g, h, j, k, l
end
local function crowd_same(x, y)
    for i = 1, 12 do
        assert(x[i] == y[i], i)
    end
end
local function crowd_list()
    return {{tag = 1, v = 1}, {tag = "x", v = 2}, {tag = {}, v = 3}, {v = 4}}
end
for _, odd in ipairs({true, 1.5, print, "y"}) do
    crowd_same({crowd_get(crowd_list(), 3000, odd)}, {crowd_slow(crowd_list(), 3000, odd)})
end
local crowd_text = {"return function(x, y)\nlocal v0 = x + y\n"}
for i = 1, 150 do
    crowd_text[#crowd_text + 1] = "local v" .. i .. " = v" .. i - 1 .. " + " .. i % 3 .. "\n"
end
local crowd_leaf = assert(load(table.concat(crowd_text) .. "return v150\nend"))()
local function crowd_deep(n, x, leaf, deep)
    n, x = n - 1, x + 1
    local a, b, c, d, e, f, g, h, j, k = x + 1, x + 2, x + 3, x + 4, x + 5, x + 6, x + 7, x + 8, x + 9, x + 10
    local s = leaf(a, k)
    s = s - leaf(b, j)
    if n > 0 then
        s = s + deep(n, x, leaf, deep)
    end
    assert(a == x + 1 and b == x + 2 and c == x + 3 and d == x + 4 and e == x + 5, n)
    assert(f == x + 6 and g == x + 7 and h == x + 8 and j == x + 9 and k == x + 10, n)
    return s
end
for depth = 1, 200 do
    assert(coroutine.wrap(crowd_deep)(depth, depth, crowd_leaf, crowd_deep) == 0)
end
end

(function()
local function list_of(...)
    return {...}
end
local function rest_of(...)
    return ...
end
local function named_of(...t)
    t[#t + 1] = "end"
    return t
end
local function pack_check(t, count, tag)
    for k = 1, count do
        assert(t[k][1] == tag + k, k)
    end
end
local kept = {}
for round = 1, 3 do
    for i = 1, 3000 do
        local count = i % 9
        local source = {}
        for k = 1, count do
            source[k] = {i + k}
        end
        local a = list_of(table.unpack(source))
        local b = table.pack(rest_of(table.unpack(source)))
        local c = table.pack(a, b)
        local d = named_of(table.unpack(source))
        assert(#a == count and next(a, count > 0 and count or nil) == nil)
        assert(#b == count and b.n == count and c.n == 2 and c[1] == a and c[2] == b)
        assert(d[count + 1] == "end" and #d == count + 1)
        if i % 50 == 0 then
            a.extra = i
            b.extra = i
            for k = count + 1, 12 do
                a[k] = {i + k}
                b[k] = {i + k}
            end
            kept[#kept + 1] = {a, b, d, i, count}
        end
        if i % 500 == 0 then
            collectgarbage()
        end
    end
    collectgarbage()
end
for _, item in ipairs(kept) do
    local a, b, d, i, count = table.unpack(item)
    pack_check(a, 12, i)
    pack_check(b, 12, i)
    pack_check(d, count, i)
    assert(a.extra == i and b.extra == i and b.n == count and #a == 12 and #b == 12)
end
for i = 1, 200 do
    local holes = list_of(nil, i, nil)
    assert((#holes == 0 or #holes == 2) and holes[2] == i and select("#", table.unpack(holes, 1, 3)) == 3)
    local nils = table.pack(nil, nil)
    assert(nils.n == 2 and #nils == 0 and next(list_of(nil)) == nil and table.pack().n == 0)
end
local dumped = load(string.dump(function(...) local t = {...} return #t, t[2] end))
for i = 1, 100 do
    local n, second = dumped(i, i + 1, i + 2)
    assert(n == 3 and second == i + 1)
end
end)();

(function()
local function counter(start)
    local n = start
    local function add(by)
        n = n + by
        return n
    end
    local function get()
        return n
    end
    return add, get
end
local made = {}
for i = 1, 4000 do
    local add, get = counter(i)
    add(1)
    assert(get() == i + 1)
    local each = {}
    for k = 1, 3 do
        local v = {i + k}
        each[k] = function(swap)
            local old = v
            v = swap or v
            return old[1]
        end
    end
    if i % 40 == 0 then
        made[#made + 1] = {add, get, each, i}
    end
    if i % 1000 == 0 then
        collectgarbage()
    end
end
collectgarbage()
for _, m in ipairs(made) do
    local add, get, each, i = table.unpack(m)
    assert(add(0.5) == i + 1.5 and get() == i + 1.5)
    for k = 1, 3 do
        assert(each[k]({-k}) == i + k and each[k]() == -k)
    end
end
end)();

(function()
local function zero() end
local function one(a) return a end
local function two(a, b) return b, a end
local function fail(a) error({a}) end
local function wait(a) return coroutine.yield(a) end
local function shapes(count)
    local total = 0
    for i = 1, count do
        local ok, none = pcall(zero)
        assert(ok and none == nil and select("#", pcall(zero)) == 1)
        local ok1, x = pcall(one, i)
        local ok2, y, z = pcall(two, i, "s")
        local bad, err = pcall(fail, i)
        assert(ok1 and x == i and ok2 and y == "s" and z == i and not bad and err[1] == i)
        assert(select("#", pcall(one, nil)) == 2 and pcall(one, i) == true)
        total = total + select(2, pcall(one, i + 0.5)) + #{pcall(two, 1, 2)}
    end
    return total
end
assert(shapes(3000) == 3000 * 3001 / 2 + 3000 * 3.5)
local co = coroutine.wrap(function()
    for i = 1, 500 do
        local ok, got = pcall(wait, i)
        assert(ok and got == -i)
    end
    return "done"
end)
local at = co()
while at ~= "done" do
    at = co(-at)
end
local function nest(depth)
    if depth == 0 then
        return 0
    end
    local ok, below = pcall(nest, depth - 1)
    return ok and below + 1 or -1
end
for i = 1, 200 do
    assert(nest(i % 100) == i % 100)
end
end)();

(function()
local function index_run(t, n, name, step, change)
    local s, a, b, f = 0, 1, 2, 0.5
    for i = 1, n do
        if i == step then
            change(t)
        end
        a, b, f = a + i, b ~ i, f + 0.25
        s = s + t[i % 40] + t.size + t[7] + a - b
        t[i % 40 + 100] = i
        t.last = f
        t[3] = b
        s = s + a + b + f
    end
    return s, a, b, f
end
local function index_want(n, step, before, after)
    local s, a, b, f = 0, 1, 2, 0.5
    local by = before
    for i = 1, n do
        if i == step then
            by = after
        end
        a, b, f = a + i, b ~ i, f + 0.25
        s = s + by(i % 40) + by("size") + by(7) + a - b
        s = s + a + b + f
    end
    return s, a, b, f
end
local function twice(k)
    return k == "size" and 5 or k * 2
end
local function thrice(k)
    return k == "size" and 6 or k * 3
end
local writes = {}
local function proxy(by)
    return setmetatable({}, {
        __index = function(_, k)
            return by(k)
        end,
        __newindex = function(_, k, v)
            if k == "last" then
                writes.last = v
                return
            elseif k == 3 then
                writes.three = v
            else
                writes[k] = v
            end
        end,
    })
end
local changes = {
    {function() end, twice},
    {function(t) getmetatable(t).__index = function(_, k) return thrice(k) end end, thrice},
    {function(t) setmetatable(t, getmetatable(proxy(thrice))) end, thrice},
    {function(t) getmetatable(t).__index = function(_, k) return thrice(k) end for k = 4, 39 do rawset(t, k, k * 3) end rawset(t, "size", 6) end, thrice},
    {function(t) getmetatable(t).__index = setmetatable({}, {__index = function(_, k) return thrice(k) end}) end, thrice},
    {function(t) getmetatable(t).__newindex = nil getmetatable(t).__index = function(_, k) return twice(k) end end, twice},
}
for at, change in ipairs(changes) do
    writes = {}
    local t = proxy(twice)
    if at == 6 then
        local s = index_run(t, 1000, "p", 500, function() end)
        change[1](t)
        assert(s == index_want(1000, 0, twice, twice) and rawget(t, 3) == nil)
        t[3], t.last = "three", "last"
        assert(rawget(t, 3) == "three" and rawget(t, "last") == "last")
    else
        local s, a, b, f = index_run(t, 4000, "p", 2001, change[1])
        local ws, wa, wb, wf = index_want(4000, 2001, twice, change[2])
        assert(s == ws and a == wa and b == wb and f == wf, at)
        assert(writes.last == f and writes.three == b and writes[100] == 4000 and rawget(t, 100) == nil)
    end
end
local hits = 0
local memo = setmetatable({}, {__index = function(t, k)
    hits = hits + 1
    local v = k * k
    t[k] = v
    return v
end})
local total = 0
for i = 1, 6000 do
    total = total + memo[i % 300 * 7]
end
local want = 0
for i = 1, 6000 do
    want = want + (i % 300 * 7) ^ 2
end
assert(total == want and hits == 300)
end)();

(function()
local held, count = 1, 0
local box = setmetatable({}, {
    __newindex = function(_, k, v)
        if k % 500 == 0 then
            held = held .. "x"
        elseif k % 500 == 1 then
            held = k
        end
        count = count + v
    end,
    __index = function(_, k)
        if k == 77 then
            held = 0.5
        end
        return nil
    end,
})
local seen = {integer = 0, float = 0, string = 0}
for i = 1, 5000 do
    local before = i * 3
    box[i] = 2
    assert(box[i % 100] == nil and before == i * 3)
    local kind = math.type(held) or type(held)
    seen[kind] = seen[kind] + 1
    if kind == "string" then
        assert(#held > 1)
        held = 1
    end
end
assert(count == 10000 and seen.string == 10 and seen.float == 4230 and seen.integer == 760)
local slow = setmetatable({}, {
    __index = function(_, k) return coroutine.yield(k) end,
    __newindex = function(_, k, v)
        if v > 900 then
            error("full at " .. k, 0)
        end
        coroutine.yield(-v)
    end,
})
local co = coroutine.create(function()
    local s = 0
    for i = 1, 2000 do
        s = s + slow[i]
        slow[i] = i
    end
    return s
end)
local sum, last = 0, nil
local ok, got = coroutine.resume(co)
while ok and coroutine.status(co) == "suspended" do
    if got > 0 then
        sum = sum + got
    end
    last = got
    ok, got = coroutine.resume(co, got)
end
assert(not ok and got == "full at 901" and last == 901 and sum == 901 * 902 // 2)
end)();

(function()
local names = {}
for i = 1, 8 do
    names[i] = "key" .. i
end
local objs = {}
for i = 1, 8 do
    objs[i] = {}
end
local function bump(t, alias, k, i)
    local v = t[k]
    if i % 50 == 0 then
        alias.key3 = "text"
    elseif i % 50 == 1 then
        alias[k] = nil
    elseif i % 50 == 2 then
        alias["grow" .. i] = i
    end
    if type(v) == "number" then
        t[k] = v + 1
    else
        t[k] = 1
    end
    return t[k]
end
local function model(keys)
    local t, want, n = {key3 = 0}, {}, 0
    for i = 1, 6000 do
        local at = i * 5 % 8 + 1
        local k = keys[at]
        local got = bump(t, t, k, i)
        local old = want[at]
        if i % 50 == 0 and keys == names then
            want[3] = "text"
        end
        if math.type(old) == "integer" then
            want[at] = old + 1
        else
            want[at] = 1
        end
        assert(got == want[at] and math.type(got) == "integer", i)
        n = n + got
    end
    for at = 1, 8 do
        assert(t[keys[at]] == want[at])
    end
    return n
end
assert(model(names) > 6000)
assert(model(objs) > 6000)
local halves = {}
for i = 1, 8 do
    halves[i] = i + 0.5
end
assert(model(halves) > 6000)

local base = {hp = 10, mp = 5}
base.__index = base
local fields = {"hp", "mp"}
for i = 1, 3000 do
    local o = setmetatable({}, base)
    local k = fields[i % 2 + 1]
    o[k] = o[k] + i
    o[k] = o[k] + 1
    assert(rawget(o, k) == base[k] + i + 1 and base.hp == 10 and base.mp == 5)
end

local function swap(t, k, v)
    local old = t[k]
    if old then
        t[k] = v
    end
    return old
end
local store = {}
for i = 1, 8 do
    store[names[i]] = {i}
end
for i = 1, 20000 do
    local old = swap(store, names[i % 8 + 1], {i})
    assert(i <= 8 or old[1] == i - 8)
end
collectgarbage()
for i = 1, 8 do
    assert(store[names[i]][1] > 19990)
end

local classes = {{__index = function() return 1 end}, {__index = function() return 2 end}}
local holder = {__index = classes[1].__index}
local probe = setmetatable({}, holder)
local index_key = {"__index", "other"}
holder.other = classes[1].__index
for i = 1, 4000 do
    local k = index_key[i % 2 + 1]
    local want = i // 1000 % 2 + 1
    if holder[k] then
        holder[k] = classes[want].__index
    end
    if k == "__index" then
        assert(probe.missing == want)
    end
end

local floats, log = {}, {}
for i = 1, 4000 do
    local f = i % 16 / 2
    floats[f] = i
    assert(floats[f] == i and floats[f + 100] == nil)
    if f == 3 then
        assert(floats[3] == i)
    end
    if i % 7 == 0 then
        floats[f] = nil
        assert(floats[f] == nil)
    end
end
local guard = setmetatable({}, {__newindex = function(t, k, v) log[#log + 1] = k rawset(t, k, v) end})
for i = 1, 2000 do
    guard[0.5] = i
    guard.x = i
    assert(guard[0.5] == i and guard.x == i)
    guard[0.5], guard.x = nil, nil
end
assert(#log == 4000 and log[3999] == 0.5 and log[4000] == "x")
assert(not pcall(function() for i = 1, 100 do floats[(i > 99 and 0.0 or 1.5) / (i > 99 and 0.0 or 1.0)] = i end end))
local reset = {x = 1}
for i = 1, 5000 do
    reset.x = nil
    assert(reset.x == nil and next(reset) == nil)
    reset.x = {i}
    assert(reset.x[1] == i)
end
end)();

(function()
local scale, offset, late = 2, 0.5, nil
local function scaled(x)
    return x * scale + offset
end
local function twice_scaled(x)
    return scaled(x) + scaled(x)
end
late = 1
local function late_sum(n)
    local s = 0
    for i = 1, n do
        s = s + late
    end
    return s
end
local function fixed_run(n, at, change)
    local s = 0
    for i = 1, n do
        if i == at then
            change()
        end
        s = s + twice_scaled(i % 4)
    end
    return s
end
local function other_offset()
    return offset
end
local other = 10
local function other_ref()
    return other
end
local n = 40000
local base = n * 1.5 * 2 * 2 + n
assert(fixed_run(n, 0) == base)
assert(fixed_run(n, n // 2 + 1, function()
    for k = 1, 2 do
        if debug.getupvalue(scaled, k) == "scale" then
            debug.setupvalue(scaled, k, 4)
        end
    end
end) == base + n / 2 * 1.5 * 2 * 2)
assert(scale == 4)
scale = nil
local wide = n * 1.5 * 4 * 2
assert(select(2, pcall(scaled, 1)):find("scale"))
debug.setupvalue(scaled, debug.getupvalue(scaled, 1) == "scale" and 1 or 2, 4)
assert(fixed_run(n, n // 2 + 1, function()
    debug.upvaluejoin(scaled, debug.getupvalue(scaled, 1) == "offset" and 1 or 2, other_ref, 1)
end) == wide + n / 2 + n / 2 * 20)
assert(other_offset() == 0.5 and scaled(1) == 14)
assert(late_sum(n) == n)
late = 2
assert(late_sum(n) == 2 * n)

local function set_local(n)
    local by = 1
    local function add(x)
        return x + by
    end
    local s = 0
    for i = 1, n do
        if i == n // 2 + 1 then
            for k = 1, 10 do
                if debug.getlocal(1, k) == "by" then
                    debug.setlocal(1, k, 3)
                end
            end
        end
        s = s + add(i)
    end
    return s
end
assert(set_local(n) == n * (n + 1) // 2 + n // 2 + n // 2 * 3)
assert(set_local(n) == n * (n + 1) // 2 + n // 2 + n // 2 * 3)

local Round = {}
Round.__index = Round
function Round:area(k)
    return self.r * self.r + k
end
local Flat = {}
Flat.__index = Flat
function Flat:area(k)
    return self.w * self.h - k
end
local function area_run(list, n, at, change)
    local s = 0
    for i = 1, n do
        if i == at then
            change()
        end
        for _, o in ipairs(list) do
            s = s + o:area(1)
        end
    end
    return s
end
local function shapes()
    local list = {}
    for i = 1, 6 do
        if i % 3 == 0 then
            list[i] = setmetatable({w = i, h = 2}, Flat)
        else
            list[i] = setmetatable({r = i, h = 2}, Round)
        end
    end
    return list
end
local list = shapes()
local whole = 1 + 4 + 16 + 25 + 4 + 6 + 12 - 2
local rounds = 6000
assert(area_run(list, rounds, 0) == rounds * whole)
local round_area = Round.area
assert(area_run(list, rounds, rounds // 2 + 1, function()
    Round.area = function() return 1 end
end) == rounds // 2 * (whole + 4 + 16))
Round.area = round_area
assert(area_run(list, rounds, rounds // 2 + 1, function()
    setmetatable(list[1], {__index = {area = function() return 100 end}})
end) == rounds // 2 * (whole * 2 + 98))
list = shapes()
assert(area_run(list, rounds, rounds // 2 + 1, function()
    rawset(list[3], "area", function() return 0 end)
end) == rounds // 2 * (whole * 2 - 5))
assert(area_run(list, rounds, 0) == rounds * (whole - 5))
list = shapes()
assert(area_run(list, rounds, rounds // 2 + 1, function()
    Flat.__index = {area = function() return 2 end}
end) == rounds // 2 * (whole + 50 + 2 * 2))
Flat.__index = Flat

local weak = setmetatable({}, {__mode = "k"})
local function short_lived(seed)
    local Kind = {}
    Kind.__index = Kind
    local by = seed
    function Kind:step(x)
        return x + by + self.v
    end
    local o = setmetatable({v = 1}, Kind)
    local s = 0
    for i = 1, 3000 do
        s = s + o:step(i)
    end
    weak[Kind.step], weak[Kind] = true, true
    return s
end
for seed = 1, 30 do
    assert(short_lived(seed) == 3000 * 3001 // 2 + 3000 * (seed + 1))
    if seed % 3 == 0 then
        collectgarbage()
    end
end
collectgarbage()
collectgarbage()
assert(next(weak) == nil)
local source = [[
local by = ...
local function add(x) return x + by end
return function(n)
    local s = 0
    for i = 1, n do s = s + add(i) end
    return s
end]]
for by = 1, 12 do
    assert(load(source)(by)(4000) == 4000 * 4001 // 2 + 4000 * by)
    collectgarbage()
end

local flag, fn = 1, math.sin
local function flagged(n)
    local count = 0
    for i = 1, n do
        if flag then
            count = count + 1
        end
    end
    return count
end
local function called(f, n)
    local count = 0
    for i = 1, n do
        local _ = f(i)
        count = count + 1
    end
    return count
end
for _, value in ipairs({1, 0.5, 2, false, 3, "x", 1.5}) do
    flag = value
    assert(flagged(20000) == (value and 20000 or 0))
end
flag = nil
assert(flagged(20000) == 0)
assert(called(fn, 20000) == 20000 and not pcall(called, setmetatable, 20000))
local function numbers(t, n)
    local count = 0
    for i = 1, n do
        if t[i % 4 + 1] then
            count = count + 1
        end
    end
    return count
end
assert(numbers({1, 2.5, 3, 4.5}, 20000) == 20000)
assert(numbers({1, 2, 3, 4}, 20000) == 20000)
assert(numbers({1.5, 2.5, 3.5, 4.5}, 20000) == 20000)
assert(numbers({1.5, false, 3, 4.5}, 20000) == 15000)
assert(numbers({nil, 2.5, 3.5, 4.5}, 20000) == 15000)

local function along(p, d)
    return (p[1] - 0.5) * d[1] + (p[2] - 0.5) * d[2] + (p[3] - 0.5) * d.z
end
local function along_run(points, d, n)
    local s = 0
    for i = 1, n do
        s = s + along(points[i % #points + 1], d)
    end
    return s
end
local ways = {{1.5, 2, z = 1}, {2, 0.5, z = 0.25}}
local points = {{0, 0, -4}, {0.5, 1, 2}, {1, 1.5, 0}, {2.5, 3, 4.5}}
for _, d in ipairs(ways) do
    local want = 0
    for _, p in ipairs(points) do
        want = want + (p[1] - 0.5) * d[1] + (p[2] - 0.5) * d[2] + (p[3] - 0.5) * d.z
    end
    assert(along_run(points, d, 20000) == want * 5000)
end
points[2][2] = "3"
assert(along_run(points, ways[1], 20000) == 5000 * (((-0.5 - 0 + 0.5 + 2) * 1.5) + (-0.5 + 2.5 + 1 + 2.5) * 2 + (-4.5 + 1.5 - 0.5 + 4)))
points[3][1] = {}
assert(not pcall(along_run, points, ways[1], 20000))
points[3][1] = math.mininteger
assert(along(points[3], {1.0, 0, z = 0}) == math.mininteger - 0.5)
assert(along_run({points[3]}, {1.0, 0, z = 0}, 3) == 3 * (math.mininteger - 0.5))
end)();

(function()
local function quotients(x, i, from, to)
    local s = 0
    for j = from, to do
        local ij = i + j - 1
        s = s + x[j - from + 1] * (1.0 / (ij * (ij - 1) * 0.5 + i))
    end
    return s
end
local function quotients_slow(x, i, from, to)
    local s = 0
    for j = from, to do
        local ij = i + j - 1
        s = s + rawget(x, j - from + 1) * (1.0 / (select(1, ij * (ij - 1)) * 0.5 + i))
    end
    return s
end
local function rows(x, y, n)
    for i = 1, n do
        local s = 0
        for j = 1, n do
            s = s + x[j] / (i * j + 1)
        end
        y[i] = s
    end
end
local function rows_slow(x, y, n)
    for i = 1, n do
        local s = 0
        for j = 1, n do
            s = s + rawget(x, j) / (select(1, i * j) + 1)
        end
        rawset(y, i, s)
    end
end
local function counters(a, b, f, g, from, n, by)
    for k = 1, n do
        local i = from + k
        a[k] = i * i
        b[k] = i * by - i
        f[k] = i / 3
        g[k] = i * i * i * 0.5
    end
    local s, d, total = 0.0, 1000.0, 5
    for k = 1, n do
        s = s + b[k] / 7
        d = d - k / 16
        total = total + k
    end
    return s, d, total
end
local function counters_slow(a, b, f, g, from, n, by)
    local s, d, total = 0.0, 1000.0, 5
    for k = 1, n do
        local i = select(1, from + k)
        rawset(a, k, i * i)
        rawset(b, k, i * by - i)
        rawset(f, k, i / 3)
        rawset(g, k, i * i * i * 0.5)
        s = s + rawget(b, k) / 7
        d = d - k / 16
        total = total + k
    end
    return s, d, total
end
local sizes = {1, 2, 3, 4, 5, 6, 7, 8, 9, 13, 400}
local starts = {0, -200, (1 << 25) - 100, (1 << 31) - 100, -(1 << 40), math.maxinteger - 200, math.mininteger}
local x = {}
for i = 1, 400 do
    x[i] = i % 7 - 2.5
end
for _ = 1, 12 do
    for _, n in ipairs(sizes) do
        local y, ys = {}, {}
        for i = 1, n do
            y[i], ys[i] = 0.0, 0.0
        end
        rows(x, y, n)
        rows_slow(x, ys, n)
        for i = 1, n do
            assert(y[i] == ys[i], i)
        end
        for _, from in ipairs(starts) do
            assert(quotients(x, 3, from + 1, from + n) == quotients_slow(x, 3, from + 1, from + n), from)
            local fast, slow = {{}, {}, {}, {}}, {{}, {}, {}, {}}
            for k = 1, n do
                for t = 1, 4 do
                    fast[t][k] = t > 2 and 0.0 or 0
                end
            end
            for _, by in ipairs({3, -7, (1 << 40) + 3, math.mininteger}) do
                local s, d, total = counters(fast[1], fast[2], fast[3], fast[4], from, n, by)
                local ws, wd, wtotal = counters_slow(slow[1], slow[2], slow[3], slow[4], from, n, by)
                assert(s == ws and d == wd and total == wtotal, from)
                for t = 1, 4 do
                    for k = 1, n do
                        assert(fast[t][k] == slow[t][k] and math.type(fast[t][k]) == math.type(slow[t][k]), k)
                    end
                end
            end
        end
    end
end

local function halve(t, u, n)
    for i = 1, n do
        t[i] = u[i] / 2
    end
end
local wide_ints = {}
for i = 0, 62 do
    for _, off in ipairs({-1, 0, 1}) do
        wide_ints[#wide_ints + 1] = (1 << i) + off
        wide_ints[#wide_ints + 1] = -(1 << i) + off
    end
end
wide_ints[#wide_ints + 1] = math.maxinteger
wide_ints[#wide_ints + 1] = math.mininteger
wide_ints[#wide_ints + 1] = (1 << 62) + (1 << 9) + 1
local halved = {}
for i = 1, #wide_ints do
    halved[i] = 0.0
end
for _ = 1, 60 do
    halve(halved, wide_ints, #wide_ints)
end
for i, v in ipairs(wide_ints) do
    assert(halved[i] == select(1, v) / 2, i)
end

local function reach(list, n)
    local s = 0
    for i = 1, n do
        local o = list[i % #list + 1]
        s = s + o.at[1] * o.k + o.at[2] - o.at[3]
    end
    return s
end
local function reach_plain(list, n)
    local s = 0
    for i = 1, n do
        local o = rawget(list, i % #list + 1)
        local at = rawget(o, "at")
        s = s + rawget(at, 1) * rawget(o, "k") + rawget(at, 2) - rawget(at, 3)
    end
    return s
end
local function snug(k, a, b, c)
    return {k = k, at = {a, b, c}}
end
local function grown(k, a, b, c)
    local o, at = {}, {}
    o.k = k
    o.at = at
    at[1] = a
    at[2] = b
    at[3] = c
    return o
end
local function crowded(k, a, b, c)
    local o = snug(k, a, b, c)
    for i = 1, 20 do
        o["pad" .. i] = i
        o.at[i + 3] = i
    end
    return o
end
local mixes = {
    {snug, snug, snug, snug},
    {grown, grown, grown, grown},
    {snug, grown, snug, crowded},
    {crowded, crowded, snug, grown},
}
for round = 1, 3 do
    for _, makers in ipairs(mixes) do
        local list = {}
        for i, make in ipairs(makers) do
            if i % 2 == 0 then
                list[i] = make(i, i, i * 2, i * 3)
            else
                list[i] = make(i, i + 0.5, i, i - 0.25)
            end
        end
        assert(reach(list, 6000) == reach_plain(list, 6000))
        list[1].at[2] = 7
        list[2].at[3] = 0.125
        list[3].k = 0.5
        assert(reach(list, 6000) == reach_plain(list, 6000))
        collectgarbage()
        assert(reach(list, 6000) == reach_plain(list, 6000))
    end
end

local function short_of(list, n)
    local s = 0
    for i = 1, n do
        local v = list[i % #list + 1]
        s = s + v[1] * 2
        if v[1] > 0 then
            s = s + v[2]
        end
        if v[0] then
            s = s + v[0]
        end
    end
    return s
end
assert(short_of({{0.5, 1}, {-1, 2.5}, {2, 3}}, 30000) == 10000 * (1.0 + 1 + -2 + 4 + 3))
assert(short_of({{-1}, {-0.5}, {-2, "x"}, {[0] = 4, 1, 2}}, 40000) == 10000 * (-2 - 1.0 - 4 + 2 + 2 + 4))
end)();

(function()
local function kind_of(t)
    if t.tag == "alpha" and t.extra then
        return nil, "extra"
    elseif t.tag == "beta" then
        return 2, "b"
    end
    return 1
end
local function scribble(x)
    local a, b, c, d, e, f, g, h, i, j, k, l = x, x, x, x, x, x, x, x, x, x, x, x
    collectgarbage("count")
    return a, b, c, d, e, f, g, h, i, j, k, l
end
local function tag_run(list, rounds)
    local s, named = 0, 0
    for _ = 1, rounds do
        assert(scribble("beta") == "beta")
        for i, t in ipairs(list) do
            local k, name = kind_of(t)
            if not k then
                named = named + #name
            elseif name == "b" then
                s = s + k * i
            else
                s = s + k
            end
        end
    end
    return s, named
end
local function heap(text)
    return text:sub(1, 2) .. text:sub(3)
end
local meta = {__index = {}}
local list = {}
for i = 1, 40 do
    list[i] = setmetatable({tag = i % 3 == 0 and "beta" or "alpha"}, meta)
end
local s, named = tag_run(list, 2000)
assert(s == 573 * 2000 and named == 0)
list[15].extra = true
for i = 5, 40, 5 do
    list[i].tag = heap(list[i].tag)
end
s, named = tag_run(list, 2000)
assert(s == 573 * 2000 and named == 0)
list[4].extra = true
s, named = tag_run(list, 2000)
assert(s == 572 * 2000 and named == 5 * 2000)

local function mixed_run(nums, n)
    local low, same = 0, 0
    for i = 1, n do
        local v = nums[i % #nums + 1]
        if v < 2.5 then
            low = low + 1
        end
        if v == 4.0 then
            same = same + 1
        end
    end
    return low, same
end
for _, case in ipairs({{1, 20000}, {math.maxinteger, 10000}, {math.mininteger, 20000}, {2, 20000}}) do
    local low, same = mixed_run({case[1], 2, 3, 4}, 40000)
    assert(low == case[2] and same == 10000)
end

local function same_run(tabs, one, n)
    local hits = 0
    for i = 1, n do
        if tabs[i % 5 + 1] == one then
            hits = hits + 1
        end
    end
    return hits
end
local tabs = {{}, {}, {}, {}, {}}
assert(same_run(tabs, tabs[3], 50000) == 10000)
local always = {__eq = function() return true end}
setmetatable(tabs[1], always)
assert(same_run(tabs, tabs[3], 50000) == 20000)

local function fill_refs(out, from, to, item)
    for i = from, to do
        out[i] = item
    end
end
local refs = {}
for round = 1, 30 do
    local from = (round - 1) * 2000 + 1
    fill_refs(refs, from, round * 2000, {n = round})
    if round % 5 == 0 then
        collectgarbage()
    else
        collectgarbage("step")
    end
    local junk = {}
    for i = 1, 3000 do
        junk[i] = {n = -i}
    end
    for i = 1, round do
        assert(refs[i * 2000].n == i and refs[i * 2000 - 1999].n == i)
    end
end
assert(#refs == 60000)

local function sum_steps(a, b, c)
    local s, n = 0, 0
    for i = a, b, c do
        s = s + i
        n = n + 1
    end
    return s, n
end
for _ = 1, 300 do
    local total, n = sum_steps(1, 100, 3)
    assert(total == 1717 and n == 34)
    total, n = sum_steps(100, 1, -3)
    assert(total == 1717 and n == 34)
    total, n = sum_steps(0, 1, 0.25)
    assert(total == 2.5 and n == 5)
    total, n = sum_steps(5, 4, 1)
    assert(total == 0 and n == 0)
    total, n = sum_steps(math.maxinteger - 2, math.maxinteger, 2)
    assert(n == 2)
end
assert(not pcall(sum_steps, 1, 2, 0))

local function sieve_run(flags, n)
    for i = 2, n do
        flags[i] = true
    end
    local count = 0
    for i = 2, n do
        if flags[i] then
            for k = i + i, n, i do
                flags[k] = false
            end
            count = count + 1
        end
    end
    return count
end
for _ = 1, 3 do
    local flags = {}
    assert(sieve_run(flags, 20000) == 2262 and sieve_run(flags, 20000) == 2262 and flags[1] == nil)
end

local wide = {}
for i = 1, 1200000 do
    wide[i] = i
end
for i = 1, 1200000, 99999 do
    assert(wide[i] == i)
end
wide[600000] = "text"
assert(wide[600000] == "text" and wide[599999] == 599999 and wide[1200000] == 1200000 and #wide == 1200000)
wide = nil
collectgarbage()

local sub, char, byte = string.sub, string.char, string.byte
local text = "abcdefghijklmnopqrstuvwxyz0123456789"
local function slice_run(n)
    local total = 0
    for i = 1, n do
        local a, b = i % 45 - 4, i % 7
        local got = sub(text, a, a + b)
        local tail = sub(text, a)
        local want = {}
        for k = a, a + b do
            if a + b < 0 and a < 0 then
                want[#want + 1] = char(byte(text, #text + k + 1))
            end
        end
        if a > 0 then
            for k = a, math.min(a + b, #text) do
                want[#want + 1] = char(byte(text, k))
            end
            assert(#tail == math.max(#text - a + 1, 0))
        elseif a == 0 then
            for k = 1, b do
                want[#want + 1] = char(byte(text, k))
            end
            assert(tail == text)
        else
            assert(#tail == -a)
        end
        if a >= 0 or a + b < 0 then
            assert(got == table.concat(want), i)
        end
        total = total + #got + #tail
    end
    return total
end
local slices = slice_run(3000)
for _ = 1, 3 do
    assert(slice_run(3000) == slices)
end
assert(not pcall(function() for i = 1, 200 do sub(text, i, i > 199 and {} or 3) end end))
end)()

;(function()
local function show(x)
    return string.format("%.17g", x)
end
local function fmod_of(a, b)
    local r = math.fmod(a, b)
    if r ~= 0 and (r < 0) ~= (b < 0) then
        r = r + b
    end
    return r
end
local odd = {0.0, -0.0, 1.0, -1.0, 2.0, -2.0, 2.5, -2.5, 1e-300, -1e-300, 5e-324, -5e-324, 1e300, -1e300, 2^53, -(2^53) - 2, 1/0, -1/0, 0/0, 123456789.75, -123456789.75}
local function mods(list, out, n)
    local count = #list
    for i = 1, n do
        local at = (i - 1) % count + 1
        local x = list[at]
        out[at * 6 - 5] = x % 2.0
        out[at * 6 - 4] = x % 68719476736.0
        out[at * 6 - 3] = x % 1.0
        out[at * 6 - 2] = x % 3.5
        out[at * 6 - 1] = x // 2.0
        out[at * 6] = x ^ 2.0
    end
end
local function mod_check(n)
    local out = {}
    for i = 1, #odd * 6 do
        out[i] = 0.0
    end
    mods(odd, out, n)
    for i, x in ipairs(odd) do
        assert(show(out[i * 6 - 5]) == show(fmod_of(x, 2.0)), x)
        assert(show(out[i * 6 - 4]) == show(fmod_of(x, 2.0^36)), x)
        assert(show(out[i * 6 - 3]) == show(fmod_of(x, 1.0)), x)
        assert(show(out[i * 6 - 2]) == show(fmod_of(x, 3.5)), x)
        local q = x / 2.0
        if q == q and q - q == 0 then
            assert(out[i * 6 - 1] == math.floor(q), x)
        end
        assert(show(out[i * 6]) == show(x * x) or x ~= x, x)
    end
end
mod_check(#odd)
mod_check(40000)

local function reversed(t, n)
    for i = 1, n do
        t[4], t[3], t[2], t[1] = nil, nil, nil, nil
        t[4], t[3], t[2], t[1] = i, i + 1, i + 2, i + 3
        for k = 5, 40 do
            t[k] = t[k - 4] ~ t[k - 1]
        end
    end
    return t[40]
end
local want = {[4] = 3000, [3] = 3001, [2] = 3002, [1] = 3003}
for k = 5, 40 do
    want[k] = want[k - 4] ~ want[k - 1]
end
assert(reversed({}, 3000) == want[40])

local function kinds_run(t, n)
    local ints, floats, texts, holes = 0, 0.0, 0, 0
    for i = 1, n do
        local v = t[i % #t + 1]
        if math.type(v) == "integer" then
            ints = ints + v
        elseif type(v) == "number" then
            floats = floats + v
        elseif type(v) == "string" then
            texts = texts + #v
        else
            holes = holes + 1
        end
    end
    return ints, floats, texts, holes
end
local a, b, c, d = kinds_run({1, "ab", 3, "cde"}, 40000)
assert(a == 40000 and b == 0 and c == 50000 and d == 0)
a, b, c, d = kinds_run({1.5, 2, 2.5, 4}, 40000)
assert(a == 60000 and b == 40000.0 and c == 0 and d == 0)
a, b, c, d = kinds_run({1, 2.5, "abc", true}, 40000)
assert(a == 10000 and b == 25000.0 and c == 30000 and d == 10000)

local function links_run(nodes, n)
    local with, without = 0, 0
    for i = 1, n do
        local node = nodes[i % #nodes + 1]
        local next = node.next
        if next then
            with = with + next.id
        else
            without = without + node.id
        end
    end
    return with, without
end
local nodes = {}
for i = 1, 8 do
    nodes[i] = {id = i, next = false}
end
for i = 1, 8, 2 do
    nodes[i].next = nodes[i + 1]
end
a, b = links_run(nodes, 40000)
assert(a == 5000 * 20 and b == 5000 * 20)
for i = 2, 8, 2 do
    nodes[i].next = nil
end
a, b = links_run(nodes, 40000)
assert(a == 5000 * 20 and b == 5000 * 20)
setmetatable(nodes[2], {__index = {next = nodes[1]}})
a, b = links_run(nodes, 40000)
assert(a == 5000 * 21 and b == 5000 * 18)

local function by_context(from, dir, n)
    local s = 0
    for i = 1, n do
        s = s + from[1] * dir[2] - from[3] * dir[1]
    end
    return s
end
local ints, reals = {1, 2, 3}, {0.5, 1.5, 2.5}
for _ = 1, 4 do
    assert(by_context(ints, reals, 5000) == 0.0 and by_context(reals, ints, 5000) == -7500.0)
    assert(math.type(by_context(ints, ints, 5000)) == "integer")
end

local function halves(heap, n)
    for i = 2, n do
        local at = i / 1
        while at > 1 do
            local up = at / 2
            if at % 2 ~= 0 then
                up = (at - 1) / 2
            end
            if heap[up] < heap[at] then
                heap[up], heap[at] = heap[at], heap[up]
            end
            at = up
        end
    end
end
local heap = {}
for i = 1, 3000 do
    heap[i] = i * 7919 % 3001
end
halves(heap, 3000)
for i = 2, 3000 do
    assert(heap[i // 2] >= heap[i])
end
local function odd_key(t, n)
    local got = 0
    for i = 1, n do
        local v = t[i / 2]
        if v then
            got = got + v
        end
    end
    return got
end
assert(odd_key({1, 2, 3, [1.5] = 100}, 5000) == 106)

local text = ("the quick brown fox "):rep(200)
local function spaces(s)
    local n, at = 0, 1
    while at <= #s do
        if s:byte(at) == 32 then
            n = n + 1
        end
        at = at + 1
    end
    return n
end
assert(spaces(text) == 800 and spaces(text) == 800)
local byte = string.byte
string.byte = function()
    return 32
end
assert(spaces(text) == #text)
string.byte = byte
assert(spaces(text) == 800)

local leaf, group = {}, {}
leaf.__index, group.__index = leaf, group
function leaf:visit(sum)
    sum[1] = sum[1] + self.n
end
function group:visit(sum)
    for _, item in ipairs(self.items) do
        item:visit(sum)
    end
end
local function tree(depth)
    if depth == 0 then
        return setmetatable({n = 1}, leaf)
    else
        return setmetatable({items = {setmetatable({n = 2}, leaf), tree(depth - 1), setmetatable({n = 3}, leaf), tree(depth - 1)}}, group)
    end
end
local root = tree(6)
for round = 1, 60 do
    local sum = {0}
    root:visit(sum)
    assert(sum[1] == 63 * 5 + 64)
    if round % 20 == 0 then
        collectgarbage()
    end
end

for _, code in ipairs({"i4", "d"}) do
    for count = 7, 32 do
        local names, values, sum = {}, {}, {}
        for i = 1, count do
            names[i] = "v" .. i
            values[i] = i * i
            sum[i] = "v" .. i .. " * " .. i
        end
        local list = table.concat(names, ", ")
        local body = "local unpack, data, n = ... local s = 0 for i = 1, n do local " .. list .. " = unpack('" .. code:rep(count) .. "', data) s = s + " .. table.concat(sum, " + ") .. " end return s"
        local cube = 0
        for i = 1, count do
            cube = cube + i * i * i
        end
        assert(load(body)(string.unpack, string.pack(code:rep(count), table.unpack(values)), 300) == 300 * cube)
    end
end

local function field_of(list, n)
    local hits, sum = 0, 0
    for i = 1, n do
        local v = list[i % #list + 1].e
        if v then
            hits = hits + 1
            sum = sum + v
        end
    end
    return hits, sum
end
local weak = setmetatable({a = 1, b = 2, c = 3, d = 4, e = 5}, {__mode = "k"})
local weak_empty = setmetatable({}, {__mode = "v"})
local weak_small = setmetatable({e = 7}, {__mode = "kv"})
local full = {a = 1, b = 2, c = 3, d = 4, e = 5}
assert(field_of({full, full}, 20000) == 20000)
a, b = field_of({full, {}, weak, weak_empty, weak_small, {z = 1}, {1, 2}, {e = 9}}, 40000)
assert(a == 20000 and b == 5000 * (5 + 5 + 7 + 9))
local cleared = {a = 1, b = 2, c = 3, d = 4, e = 5}
for k in pairs(cleared) do
    cleared[k] = nil
end
a, b = field_of({full, cleared}, 20000)
assert(a == 10000 and b == 50000)

local function writer_of(list, n)
    for i = 1, n do
        list[i % #list + 1].write = nil
        local ok = list[i % #list + 1].write
        if ok then
            return ok
        end
    end
end
assert(writer_of({{}, {write = 1}}, 5000) == nil)
local function method_of(list, n)
    local count = 0
    for i = 1, n do
        if list[i % #list + 1].write then
            count = count + 1
        end
    end
    return count
end
assert(method_of({{}, {write = 1}}, 20000) == 10000)
assert(method_of({{}, io.stdout, {write = 1}, io.stderr}, 20000) == 15000)
assert(not pcall(method_of, {{}, {write = 1}, 5}, 100))

local long = ("k"):rep(40)
local function name_of(s)
    if s == "alpha" then
        return 1
    elseif s == "beta" then
        return 2
    elseif s == "gamma" then
        return 3
    elseif s == "kkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkkk" then
        return 4
    else
        return 5
    end
end
local function names_run(list, n)
    local counts = {0, 0, 0, 0, 0}
    for i = 1, n do
        local which = name_of(list[i % #list + 1])
        counts[which] = counts[which] + 1
    end
    return table.concat(counts, " ")
end
local half = {"al", "be", "gam", "del", ("k"):rep(20)}
local rest = {"pha", "ta", "ma", "ta", ("k"):rep(20)}
local function built_run(n)
    local counts = {0, 0, 0, 0, 0}
    local x = 0.5
    for i = 1, n do
        local at = i % 5 + 1
        local which = name_of(half[at] .. rest[at])
        counts[which] = counts[which] + 1
        x = x + 0.25
    end
    return table.concat(counts, " "), x
end
assert(names_run({"alpha", "beta", "gamma", long, "omega"}, 20000) == "4000 4000 4000 4000 4000")
a, b = built_run(20000)
assert(a == "4000 4000 4000 4000 4000" and b == 5000.5)
assert(names_run({"alpha", "beta", "gamma", long, "omega"}, 20000) == "4000 4000 4000 4000 4000")

local base, derived, other_kind = {}, {}, {}
base.__index, derived.__index, other_kind.__index = base, setmetatable(derived, base), other_kind
function base:size()
    return self.n
end
function derived:extra()
    return self.n * 2
end
local function extras(list, n)
    local s = 0
    for i = 1, n do
        local v = list[i % #list + 1]
        s = s + 1
        if v.extra then
            s = s + v:extra()
        end
        if v.size then
            s = s + v:size()
        end
    end
    return s
end
local mix = {setmetatable({n = 1}, base), setmetatable({n = 2}, derived), setmetatable({n = 3}, other_kind)}
assert(extras(mix, 30000) == 30000 + 10000 * (1 + 4 + 2))
function other_kind:extra()
    return 100
end
assert(extras(mix, 30000) == 30000 + 10000 * (1 + 4 + 2 + 100))
derived.extra = nil
assert(extras(mix, 30000) == 30000 + 10000 * (1 + 2 + 100))

do
    local lookup = {[0] = 5}
    for i = 1, 40 do
        lookup[i] = i
    end
    local function outside(list, n)
        local s = 0
        for i = 1, n do
            s = s + list[i * 7 % 41]
        end
        return s
    end
    assert(outside(lookup, 41 * 1000) == 825 * 1000)
    assert(outside(lookup, 41 * 1000) == 825 * 1000)

    local function first_read(t, n)
        local s = 0
        for i = 1, n do
            local x = t[i]
            s = s + (x or 1)
        end
        return s
    end
    for round = 1, 300 do
        local t = {}
        for i = 1, 20 do
            t[i] = i
        end
        if round % 3 == 0 then
            t[10] = 0.5
        elseif round % 3 == 1 then
            t[20] = nil
        end
        local s = first_read(t, 40)
        if round % 3 == 0 then
            assert(s == 220.5)
        elseif round % 3 == 1 then
            assert(s == 211)
        else
            assert(s == 230)
        end
    end

    local function scatter(t, n)
        for i = 1, n do
            local key = i * 13 % 64
            t[key] = i
            if t[key] ~= i then
                return key
            end
        end
    end
    for _ = 1, 20 do
        local t = {}
        assert(scatter(t, 2000) == nil)
        for key = 0, 63 do
            assert(t[key] * 13 % 64 == key and t[key] > 1936)
        end
    end

    local function pick(t, i)
        local v = t[i % 9]
        if v == nil then
            return -1
        else
            return v
        end
    end
    local function through(t, n)
        local s = 0
        for i = 1, n do
            s = s + pick(t, i)
        end
        return s
    end
    assert(through({[0] = 100, 1, 2, 3, 4, 5, 6, 7}, 9000) == 127000)
    assert(through({1, 2, 3, 4.5, 5, 6, 7, 8}, 9000) == 35500)

    local function add(y, a, ka, b, kb)
        local carry, n = 0, #a
        local na, nb = n, #b
        if na > nb then
            b[na] = 0
        elseif na < nb then
            a[nb] = 0
            n = nb
        end
        for i = 1, n do
            local x = a[i] * ka + b[i] * kb + carry
            if x < 2 ^ 36 and x >= 0 then
                carry = 0
                y[i] = x
            else
                local d = x % 2 ^ 36
                carry = (x - d) / 2 ^ 36
                y[i] = d
            end
        end
        y[n + 1] = nil
        if carry ~= 0 then
            y[n + 1] = carry
        end
        if na > nb then
            b[na] = nil
        elseif na < nb and y ~= a then
            a[nb] = nil
        end
        return y
    end
    local function residue(t)
        local sum = 0
        for i = #t, 1, -1 do
            sum = (sum * ((1 << 36) % 8191) + t[i]) % 8191
        end
        return sum
    end
    local x, y, z = {1}, {1}, {}
    for step = 1, 1500 do
        local want = (residue(x) * 3 + residue(y) * 5) % 8191
        add(z, x, 3, y, 5)
        assert(residue(z) == want, step)
        x, y, z = y, z, x
    end
    assert(#y > 20)
end

do
    local parent = {link = "parent", size = 3}
    local class = setmetatable({kind = "class"}, {__index = parent})
    class.__index = class
    local log = {}
    local logged = {__index = class, __newindex = function(t, k, v)
        log[#log + 1] = k
        rawset(t, k, v)
    end}
    local function node(meta)
        local t = {link = 1, name = "n", mark = true}
        if meta then
            setmetatable(t, meta)
        end
        return t
    end
    local function toggle(t, n)
        local nils, sum, others = 0, 0, 0
        for i = 1, n do
            if i % 3 == 0 then
                t.link = nil
            elseif i % 3 == 1 then
                t.link = i
            end
            local v = t.link
            if v == nil then
                nils = nils + 1
            elseif v == "parent" then
                others = others + 1
            else
                sum = sum + v
            end
        end
        return nils, sum, others
    end
    for _ = 1, 3 do
        a, b, c = toggle(node(), 3000)
        assert(a == 1000 and b == 2999000 and c == 0)
        a, b, c = toggle(node(class), 3000)
        assert(a == 0 and b == 2999000 and c == 1000)
        log = {}
        a, b, c = toggle(node(logged), 3000)
        assert(a == 0 and b == 2999000 and c == 1000)
        assert(#log == 999 and log[1] == "link")
    end

    local function walk(first)
        local n, at = 0, first
        while at do
            n = n + 1
            at = at.next
        end
        return n
    end
    local function chain(n, meta)
        local first
        for i = 1, n do
            local t = {next = first, id = i}
            if i == 1 then
                t.next = t
                t.next = nil
            end
            if meta then
                setmetatable(t, meta)
            end
            first = t
        end
        return first
    end
    for i = 1, 200 do
        assert(walk(chain(i % 7 + 1)) == i % 7 + 1)
        assert(walk(chain(i % 7 + 1, class)) == i % 7 + 1)
    end

    local function by_key(t, keys, n)
        local hits = 0
        for i = 1, n do
            local key = keys[i % #keys + 1]
            if t[key] == nil then
                t[key] = i
                hits = hits + 1
            else
                t[key] = nil
            end
        end
        return hits
    end
    local objects = {{}, {}, {}, print, coroutine.create(print)}
    assert(by_key({}, objects, 5000) == 2500)
    assert(by_key({}, {"p", "q", "r"}, 6000) == 3000)
    assert(by_key(setmetatable({}, class), {"p", "q", "r"}, 6000) == 3000)
    log = {}
    assert(by_key(setmetatable({}, logged), {"p", "q", "r"}, 6000) == 3000 and #log == 3000)
    assert(by_key({}, {0.5, 1.5, 2.5}, 6000) == 3000)

    local function unset(t, n)
        for i = 1, n do
            t.gone = nil
            t.never = nil
            if i % 100 == 0 then
                t.gone = i
            end
        end
        return t.gone, t.never
    end
    log = {}
    a, b = unset(setmetatable({}, class), 2050)
    assert(a == nil and b == nil)
    a, b = unset({gone = 1}, 2000)
    assert(a == 2000 and b == nil)
    a, b = unset(setmetatable({gone = 1}, logged), 2000)
    assert(a == 2000 and b == nil)
    local gone, never = 0, 0
    for _, k in ipairs(log) do
        if k == "gone" then
            gone = gone + 1
        else
            never = never + 1
        end
    end
    assert(never == 2000 and gone == 2000)
end

do
    local Base = {}
    Base.__index = Base
    function Base:area()
        return self.w
    end
    function Base:grow(n)
        self.w = self.w + n
        return self.w
    end
    local Wide = setmetatable({p1 = 1, p2 = 2, p3 = 3, p4 = 4}, {__index = Base})
    Wide.__index = Wide
    function Wide:area()
        return self.w * self.h
    end
    function Wide:extra()
        return self.h
    end
    local function make(i, is_wide)
        if is_wide then
            return setmetatable({w = i, h = 2, x = 0, y = 0, z = 0}, Wide)
        else
            return setmetatable({w = i}, Base)
        end
    end
    local function fill(pattern)
        local list = {}
        for i = 1, 60 do
            list[i] = make(i % 5 + 1, pattern(i))
        end
        return list
    end
    local function one(list, n)
        local sum = 0
        for i = 1, n do
            local a = list[i % #list + 1]
            sum = sum + a:area() + a:grow(i % 3 - 1)
            if a.extra then
                sum = sum + a:extra()
            end
        end
        return sum
    end
    local function two(list, n)
        local sum = 0
        for i = 1, n do
            local a, b = list[i % #list + 1], list[i * 7 % #list + 1]
            sum = sum + a:area() * 3 + b:area()
            if b.extra then
                sum = sum - a:grow(0)
            end
        end
        return sum
    end
    local function nested(list, n)
        local sum = 0
        for i = 1, n do
            local first = list[i % #list + 1]
            sum = sum + first:area()
            for j = 1, 9 do
                local a = list[j]
                sum = sum + a:area() - a:grow(0)
            end
            sum = sum + first:grow(0)
        end
        return sum
    end
    local function width(o)
        return rawget(o, "w")
    end
    local function is_wide(o)
        return getmetatable(o) == Wide
    end
    local function plain_area(o)
        if is_wide(o) then
            return width(o) * rawget(o, "h")
        else
            return width(o)
        end
    end
    local function one_plain(list, n)
        local sum = 0
        for i = 1, n do
            local a = list[i % #list + 1]
            sum = sum + plain_area(a)
            rawset(a, "w", width(a) + i % 3 - 1)
            sum = sum + width(a)
            if rawget(Wide, "extra") and is_wide(a) then
                sum = sum + rawget(a, "h")
            end
        end
        return sum
    end
    local function two_plain(list, n)
        local sum = 0
        for i = 1, n do
            local x, y = list[i % #list + 1], list[i * 7 % #list + 1]
            sum = sum + plain_area(x) * 3 + plain_area(y)
            if rawget(Wide, "extra") and is_wide(y) then
                sum = sum - width(x)
            end
        end
        return sum
    end
    local function nested_plain(list, n)
        local sum = 0
        for i = 1, n do
            local first = list[i % #list + 1]
            sum = sum + plain_area(first)
            for j = 1, 9 do
                sum = sum + plain_area(list[j]) - width(list[j])
            end
            sum = sum + width(first)
        end
        return sum
    end
    local patterns = {
        function(i) return i % 3 == 0 end,
        function(i) return i * i % 7 < 3 end,
        function() return true end,
        function() return false end,
        function(i) return i > 30 end,
    }
    local extra = Wide.extra
    for round = 1, 3 do
        for _, pattern in ipairs(patterns) do
            assert(one(fill(pattern), 6000) == one_plain(fill(pattern), 6000))
            assert(two(fill(pattern), 6000) == two_plain(fill(pattern), 6000))
            assert(nested(fill(pattern), 900) == nested_plain(fill(pattern), 900))
        end
        if round == 1 then
            Wide.extra = nil
        else
            Wide.extra = extra
            for i = 1, 20 do
                Base["pad" .. i] = i
            end
        end
    end
end

do
    local function same(a, b)
        return a == b or (a ~= a and b ~= b)
    end
    local names = {"sin", "cos", "tan", "asin", "acos", "atan", "exp", "log", "sqrt"}
    local direct = {
        sin = function(x, n) local s = 0.0 for i = 1, n do s = s * 0.5 + math.sin(x + i) end return s end,
        cos = function(x, n) local s = 0.0 for i = 1, n do s = s * 0.5 + math.cos(x + i) end return s end,
        tan = function(x, n) local s = 0.0 for i = 1, n do s = s * 0.5 + math.tan(x + i) end return s end,
        asin = function(x, n) local s = 0.0 for i = 1, n do s = s * 0.5 + math.asin((x + i) / 4000) end return s end,
        acos = function(x, n) local s = 0.0 for i = 1, n do s = s * 0.5 + math.acos((x + i) / 4000) end return s end,
        atan = function(x, n) local s = 0.0 for i = 1, n do s = s * 0.5 + math.atan(x + i) + math.atan(x - i, i) end return s end,
        exp = function(x, n) local s = 0.0 for i = 1, n do s = s * 0.5 + math.exp((x + i) / 100) end return s end,
        log = function(x, n) local s = 0.0 for i = 1, n do s = s * 0.5 + math.log(x + i) end return s end,
    }
    local function slow(name, x, n)
        local s = 0.0
        for i = 1, n do
            local at = x + i
            if name == "asin" or name == "acos" then
                at = at / 4000
            elseif name == "exp" then
                at = at / 100
            end
            local _, v = pcall(math[name], at)
            s = s * 0.5 + v
            if name == "atan" then
                _, v = pcall(math.atan, x - i, i)
                s = s + v
            end
        end
        return s
    end
    for name, run in pairs(direct) do
        assert(same(run(0.25, 3000), slow(name, 0.25, 3000)), name)
        assert(same(run(3, 3000), slow(name, 3, 3000)), name)
    end

    local function any(list, n)
        local s = 0.0
        for i = 1, n do
            s = s * 0.5 + list[i % #list + 1](0.5)
        end
        return s
    end
    local function held(f, n)
        local s = 0.0
        for i = 1, n do
            s = s + f(i % 7 / 8)
        end
        return s
    end
    local fns, want = {}, 0.0
    for i, name in ipairs(names) do
        fns[i] = math[name]
    end
    for i = 1, 4000 do
        local _, v = pcall(fns[i % #fns + 1], 0.5)
        want = want * 0.5 + v
    end
    assert(any(fns, 4000) == want)
    for _, f in ipairs(fns) do
        local sum = 0.0
        for i = 1, 3000 do
            local _, v = pcall(f, i % 7 / 8)
            sum = sum + v
        end
        assert(same(held(f, 3000), sum))
    end
    assert(held(function(x) return x * 8 end, 7) == 21.0)

    local env = {sin = math.sin}
    local function swapped(n)
        local s = 0.0
        for i = 1, n do
            s = s + env.sin(0)
            if i == 3000 then
                env.sin = function() return 1 end
            end
        end
        return s
    end
    assert(swapped(4000) == 1000.0)

    local function crowded(n)
        local a, b, c, d, e, f, g, h = 1, 2, 3, 4, 5, 6, 7, 8
        local p, q, r, s, t, u = 0.5, 1.5, 2.5, 3.5, 4.5, 5.5
        for i = 1, n do
            local x = math.sin(0.0)
            a, b, c, d, e, f, g, h = b, c, d, e, f, g, h, a + i % 2
            p, q, r, s, t, u = q, r, s, t, u, p + x
        end
        return a * 3 + b * 5 + c * 7 + d * 11 + e * 13 + f * 17 + g * 19 + h * 23, p * 3 + q * 5 + r * 7 + s * 11 + t * 13 + u * 17
    end
    local function crowded_plain(n)
        local list, floats = {1, 2, 3, 4, 5, 6, 7, 8}, {0.5, 1.5, 2.5, 3.5, 4.5, 5.5}
        for i = 1, n do
            table.insert(list, table.remove(list, 1) + i % 2)
            table.insert(floats, table.remove(floats, 1))
        end
        local ints, sum = 0, 0.0
        for i, by in ipairs({3, 5, 7, 11, 13, 17, 19, 23}) do
            ints = ints + list[i] * by
        end
        for i, by in ipairs({3, 5, 7, 11, 13, 17}) do
            sum = sum + floats[i] * by
        end
        return ints, sum
    end
    local x, y = crowded(5000)
    local px, py = crowded_plain(5000)
    assert(x == px and y == py)

    local function tail(v)
        return math.cos(v)
    end
    local function through(n)
        local s = 0
        for _ = 1, n do
            s = s + tail(0)
        end
        return s
    end
    assert(through(4000) == 4000.0)
    local function bad(v, n)
        local s = 0
        for i = 1, n do
            local arg = i
            if i == n then
                arg = v
            end
            s = s + math.sin(arg)
        end
        return s
    end
    local ok, err = pcall(bad, {}, 4000)
    assert(not ok and err:find("number expected, got table", 1, true), err)
    ok, err = pcall(bad, nil, 4000)
    assert(not ok and err:find("number expected, got", 1, true), err)
    assert(pcall(bad, "1", 4000))
end

do
    local function list(n, by)
        local t = {}
        for i = 1, n do
            t[i] = i * by
        end
        return t
    end
    local function equal(a, b)
        assert(#a == #b)
        for i = 1, #a do
            assert(a[i] == b[i] and math.type(a[i]) == math.type(b[i]), i)
        end
    end
    local function run(fast, slow, by)
        for _, n in ipairs({1, 2, 3, 4, 40, 3000}) do
            local a, b = list(n, by), list(n, by)
            local x, y = fast(a, a, n), slow(b, b, n)
            assert(x == y)
            equal(a, b)
            local c, d = list(n, by), list(n, by)
            x, y = fast(a, c, n), slow(b, d, n)
            assert(x == y)
            equal(a, b)
            equal(c, d)
        end
    end
    local function up(a, b, n)
        for i = 2, n do
            a[i] = (a[i - 1] + b[i]) % 1021
        end
    end
    local function up_plain(a, b, n)
        for i = 2, n do
            rawset(a, i, (rawget(a, i - 1) + rawget(b, i)) % 1021)
        end
    end
    local function down(a, b, n)
        for i = n - 1, 1, -1 do
            a[i] = (a[i + 1] + b[i]) % 1021
        end
    end
    local function down_plain(a, b, n)
        for i = n - 1, 1, -1 do
            rawset(a, i, (rawget(a, i + 1) + rawget(b, i)) % 1021)
        end
    end
    local function other(a, b, n)
        for i = 2, n do
            a[i] = a[i - 1] + 1
            b[i] = b[i] % 7
        end
    end
    local function other_plain(a, b, n)
        for i = 2, n do
            rawset(a, i, rawget(a, i - 1) + 1)
            rawset(b, i, rawget(b, i) % 7)
        end
    end
    local function before(a, b, n)
        for i = 2, n do
            b[i] = b[i] % 7
            a[i] = a[i - 1] + 1
        end
    end
    local function before_plain(a, b, n)
        for i = 2, n do
            rawset(b, i, rawget(b, i) % 7)
            rawset(a, i, rawget(a, i - 1) + 1)
        end
    end
    local function some(a, b, n)
        local s = 0
        for i = 2, n do
            if b[i] % 3 ~= 0 then
                s = s + a[i - 1]
            end
            a[i] = i % 5
        end
        return s
    end
    local function some_plain(a, b, n)
        local s = 0
        for i = 2, n do
            if rawget(b, i) % 3 ~= 0 then
                s = s + rawget(a, i - 1)
            end
            rawset(a, i, i % 5)
        end
        return s
    end
    local function maybe(a, b, n)
        for i = 2, n do
            local v = a[i - 1]
            if i % 3 ~= 0 then
                a[i] = v + b[i] % 2
            end
        end
    end
    local function maybe_plain(a, b, n)
        for i = 2, n do
            local v = rawget(a, i - 1)
            if i % 3 ~= 0 then
                rawset(a, i, v + rawget(b, i) % 2)
            end
        end
    end
    local function apart(a, b, n)
        for i = 3, n do
            a[i] = a[i - 2] + b[i] % 2
        end
    end
    local function apart_plain(a, b, n)
        for i = 3, n do
            rawset(a, i, rawget(a, i - 2) + rawget(b, i) % 2)
        end
    end
    for _, by in ipairs({1, 0.5}) do
        run(up, up_plain, by)
        run(down, down_plain, by)
        run(other, other_plain, by)
        run(before, before_plain, by)
        run(some, some_plain, by)
        run(maybe, maybe_plain, by)
        run(apart, apart_plain, by)
    end

    local function relax(g, m, n, rounds)
        for _ = 1, rounds do
            for i = 2, m - 1 do
                local row, above, below = g[i], g[i - 1], g[i + 1]
                for j = 2, n - 1 do
                    row[j] = 0.25 * (above[j] + below[j] + row[j - 1] + row[j + 1]) - 0.5 * row[j]
                end
            end
        end
    end
    local function relax_plain(g, m, n, rounds)
        for _ = 1, rounds do
            for i = 2, m - 1 do
                for j = 2, n - 1 do
                    local near = rawget(g[i - 1], j) + rawget(g[i + 1], j) + rawget(g[i], j - 1) + rawget(g[i], j + 1)
                    rawset(g[i], j, 0.25 * near - 0.5 * rawget(g[i], j))
                end
            end
        end
    end
    local function grid(m, n, is_same)
        local g = {}
        for i = 1, m do
            g[i] = {}
            for j = 1, n do
                g[i][j] = (i * 31 + j * 17) % 23 + 0.5
            end
        end
        if is_same then
            g[3] = g[4]
        end
        return g
    end
    for _, is_same in ipairs({false, true}) do
        local a, b = grid(20, 30, is_same), grid(20, 30, is_same)
        relax(a, 20, 30, 20)
        relax_plain(b, 20, 30, 20)
        for i = 1, 20 do
            equal(a[i], b[i])
        end
    end

    local function fields(o, p, n)
        local s = 0
        for i = 1, n do
            s = s + o.v
            o.v = o.v + i % 3
            if i % 100 == 0 then
                p.v = 5
            end
        end
        return s + o.v
    end
    local function fields_plain(o, p, n)
        local s = 0
        for i = 1, n do
            s = s + rawget(o, "v")
            rawset(o, "v", rawget(o, "v") + i % 3)
            if i % 100 == 0 then
                rawset(p, "v", 5)
            end
        end
        return s + rawget(o, "v")
    end
    local o, p = {v = 1}, {v = 1}
    assert(fields(o, {v = 0}, 5000) == fields_plain(p, {v = 0}, 5000))
    assert(fields(o, o, 5000) == fields_plain(p, p, 5000) and o.v == p.v)

    local cell = 0
    local function get_cell()
        return cell
    end
    local function cells(n)
        local s = 0
        for i = 1, n do
            s = s + cell
            cell = i % 11
        end
        return s
    end
    assert(cells(1) == 0 and get_cell() == 1)
    assert(cells(5500) == 1 + 500 * 55 and get_cell() == 0)
    cell = 0.5
    assert(cells(5500) == 0.5 + 500 * 55)
    cell = "2"
    assert(cells(5500) == 2 + 500 * 55)
end

do
    local function above(a, b)
        return a > b
    end
    local function sift(heap, at)
        local left, right, child = 2 * at, 2 * at + 1, nil
        if right > heap.size then
            if left > heap.size then
                return
            end
            child = left
        elseif heap.less(heap.list[left], heap.list[right]) then
            child = left
        else
            child = right
        end
        if not heap.less(heap.list[at], heap.list[child]) then
            heap.list[at], heap.list[child] = heap.list[child], heap.list[at]
            sift(heap, child)
        end
    end
    local function sorted(n, value, less)
        local heap, out = {list = {}, size = n, less = less}, {}
        for i = 1, n do
            heap.list[i] = value(i)
        end
        for i = n // 2, 1, -1 do
            sift(heap, i)
        end
        for i = 1, n do
            out[i] = heap.list[1]
            heap.list[1] = heap.list[heap.size]
            heap.list[heap.size] = nil
            heap.size = heap.size - 1
            sift(heap, 1)
        end
        assert(#heap.list == 0)
        return out
    end
    local function check(n, value, less, lt)
        local out, want = sorted(n, value, less), {}
        for i = 1, n do
            want[i] = value(i)
        end
        table.sort(want, lt)
        for i = 1, n do
            assert(out[i] == want[i], i)
        end
    end
    local kinds = {
        function(i) return i * 7919 % 1009 end,
        function(i) return i * 7919 % 1009 + 0.5 end,
        function(i) return "k" .. i * 7919 % 1009 end,
        function(i)
            if i % 3 == 0 then
                return i * 7919 % 1009 + 0.5
            else
                return i * 7919 % 1009
            end
        end,
    }
    for _ = 1, 2 do
        for _, value in ipairs(kinds) do
            check(3000, value, function(a, b) return a < b end)
            check(3000, value, above, above)
        end
    end
    local ok, err = pcall(sorted, 500, function(i)
        if i == 7 then
            return {}
        else
            return i
        end
    end, function(a, b) return a < b end)
    assert(not ok and err:find("attempt to compare", 1, true), err)
    local yielding = coroutine.wrap(function()
        check(400, kinds[1], function(a, b)
            coroutine.yield(true)
            return a < b
        end)
        return "done"
    end)
    local got
    repeat
        got = yielding()
    until got ~= true
    assert(got == "done")

    local function total(o, n)
        local s = o.base
        for i = 1, n do
            s = s + o.list[i] * o.scale
        end
        o.calls = o.calls + 1
        return s, o.calls
    end
    local function total_plain(o, n)
        local s = rawget(o, "base")
        for i = 1, n do
            s = s + rawget(rawget(o, "list"), i) * rawget(o, "scale")
        end
        return s
    end
    local shapes = {
        {base = 1, scale = 2, calls = 0, list = {1, 2, 3, 4, 5, 6, 7, 8}},
        {base = 0.5, scale = 2, calls = 0, list = {1, 2, 3, 4, 5, 6, 7, 8}},
        {base = 1, scale = 0.5, calls = 0, list = {1.5, 2.5, 3.5, 4.5, 5.5, 6.5, 7.5, 8.5}},
        {calls = 0, base = 3, list = {1, 2.5, 3, 4.5, 5, 6.5, 7, 8.5}, scale = 1, more = 1, pad = 2},
    }
    for _, o in ipairs(shapes) do
        for i = 1, 4000 do
            local s, calls = total(o, i % 9)
            assert(s == total_plain(o, i % 9) and calls == i)
        end
    end
    for i = 1, 8000 do
        local o = shapes[i % #shapes + 1]
        assert(total(o, i % 9) == total_plain(o, i % 9))
    end
    shapes[1].list[4] = nil
    ok, err = pcall(total, shapes[1], 8)
    assert(not ok and err:find("arithmetic on a nil value", 1, true), err)
    local proxy = setmetatable({}, {__index = shapes[2], __newindex = function(t, k, v) rawset(t, k, v) end})
    assert(total(proxy, 8) == total_plain(shapes[2], 8))

    local depth = 0
    local function dive(o, n)
        o.a = o.a + o.b
        o.b = o.b + o.a % 3 + o.b % 2
        o.a = o.a % 1000 + o.b % 5
        o.b = o.b % 1000 + o.a % 7
        if n > 0 then
            dive(o, n - 1)
        end
        depth = depth + 1
    end
    local o = {a = 1, b = 2}
    local x, y = 1, 2
    for _ = 1, 100 do
        dive(o, 50)
        for _ = 0, 50 do
            x = x + y
            y = y + x % 3 + y % 2
            x = x % 1000 + y % 5
            y = y % 1000 + x % 7
        end
        assert(o.a == x and o.b == y)
    end
    assert(depth == 5100)
    assert(not pcall(function()
        local function forever(p)
            p.a = p.a + p.b
            p.b = p.b + p.a % 3 + p.b
            forever(p)
            p.a = 0
        end
        forever({a = 1, b = 2})
    end))
end

do
    local function fib(n)
        if n < 2 then
            return 1
        end
        return fib(n - 2) + fib(n - 1)
    end
    for _ = 1, 3 do
        assert(fib(22) == 28657 and fib(22.0) == 28657 and math.type(fib(22)) == "integer")
    end

    local function tree(n, leaf)
        if n == 0 then
            return leaf
        end
        local l = tree(n - 1, leaf)
        local r = tree(n - 1, leaf)
        if l == nil then
            return nil
        elseif n % 2 == 0 then
            return l + r
        else
            return (l + r) / 2
        end
    end
    for _ = 1, 40 do
        assert(tree(9, 1) == 16.0 and tree(9, 0.5) == 8.0)
        assert(tree(9, nil) == nil and tree(9, "3") == 48.0)
    end

    local function kinds(n)
        if n == 0 then
            return 0
        end
        local v = kinds(n - 1)
        if n % 97 == 0 then
            return tostring(v)
        elseif type(v) == "string" then
            return tonumber(v) + 0.5
        elseif v ~= math.floor(v) then
            return math.floor(v) + 1
        else
            return v + 1
        end
    end
    for n = 1, 600 do
        local v = 0
        for i = 1, n do
            if i % 97 == 0 then
                v = tostring(v)
            elseif type(v) == "string" then
                v = tonumber(v) + 0.5
            elseif v ~= math.floor(v) then
                v = math.floor(v) + 1
            else
                v = v + 1
            end
        end
        assert(kinds(n) == v)
    end

    local seen = 0
    local function visit(n)
        if n > 0 then
            visit(n - 1)
            seen = seen + n
            visit(n - 2)
        end
    end
    local function visited(n)
        if n > 0 then
            return visited(n - 1) + n + visited(n - 2)
        else
            return 0
        end
    end
    for _ = 1, 5 do
        seen = 0
        visit(20)
        assert(seen == visited(20))
    end

    local function many(n)
        if n == 0 then
            return 1, "two", 3.5
        elseif n % 3 == 0 then
            return (many(n - 1))
        elseif n % 3 == 1 then
            local a, b, c = many(n - 1)
            return a + 1, b, c
        else
            local a = many(n - 1)
            return a
        end
    end
    for _ = 1, 200 do
        assert(select("#", many(30)) == 1 and many(30) == 11 and select("#", many(31)) == 3)
    end

    local function deep(n)
        if n == 0 then
            return 0
        end
        return 1 + deep(n - 1)
    end
    for _ = 1, 20 do
        assert(coroutine.wrap(function() return deep(5000) end)() == 5000)
    end
    assert(deep(100000) == 100000)
    local function endless(n)
        return 1 + endless(n + 1)
    end
    for _ = 1, 3 do
        local ok, err = pcall(endless, 1)
        assert(not ok and tostring(err):find("stack overflow", 1, true))
    end
    assert(deep(1000) == 1000)

    local function inorder(n)
        if n > 0 then
            local a = inorder(n - 1)
            coroutine.yield(n)
            local b = inorder(n - 1)
            return a + b + 1
        end
        return 0
    end
    for _ = 1, 30 do
        local count, sum = 0, 0
        local co = coroutine.create(function() return inorder(9), "end" end)
        local ok, v, last = coroutine.resume(co)
        while last == nil do
            count, sum = count + 1, sum + v
            ok, v, last = coroutine.resume(co)
        end
        assert(ok and v == 511 and count == 511 and sum == 1013)
    end

    local function failing(n, at)
        if n == at then
            error({at = n})
        elseif n == 0 then
            return 0
        end
        return failing(n - 1, at) + failing(n - 1, -1) - failing(n - 1, -1) + 1
    end
    for i = 0, 6 do
        for _ = 1, 20 do
            assert(failing(6, -1) == 6)
            local ok, err = pcall(failing, 6, i)
            assert(not ok and err.at == i)
        end
    end
    local function levels(n)
        if n == 0 then
            local depth = 0
            while debug.getinfo(depth + 1, "f") and debug.getinfo(depth + 1, "f").func == levels do
                depth = depth + 1
            end
            local name, value = debug.getlocal(4, 1)
            return depth * 1000 + value, name
        end
        local below, name = levels(n - 1)
        return below, name
    end
    local function levels_one(n)
        if n == 0 then
            local depth = 0
            while debug.getinfo(depth + 1, "f") and debug.getinfo(depth + 1, "f").func == levels_one do
                depth = depth + 1
            end
            return depth
        end
        local below = levels_one(n - 1)
        return below + 0
    end
    for _ = 1, 300 do
        local v, name = levels(8)
        assert(v == 9003 and name == "n" and levels_one(8) == 9)
    end

    local function hooked(n, on)
        if n == 0 then
            if on then
                debug.sethook(function() end, "l")
            end
            return 1
        end
        return hooked(n - 1, on) + hooked(n - 1, false)
    end
    for i = 1, 60 do
        assert(hooked(8, i % 20 == 0) == 256)
        debug.sethook()
    end

    local function counter(n)
        local made = 0
        local function add(k)
            made = made + 1
            if k > 0 then
                local v = add(k - 1)
                made = made + v
                return add(k - 1) + made % 3
            end
            return made % 5
        end
        local last = add(n)
        return made, last
    end
    local function counter_plain(n)
        local box = {made = 0}
        local add
        add = function(k)
            rawset(box, "made", rawget(box, "made") + 1)
            if k > 0 then
                local v = select(1, add(k - 1))
                rawset(box, "made", rawget(box, "made") + v)
                return select(1, add(k - 1)) + rawget(box, "made") % 3
            end
            return rawget(box, "made") % 5
        end
        local last = add(n)
        return box.made, last
    end
    for i = 1, 60 do
        local a, b = counter(i % 9)
        local c, d = counter_plain(i % 9)
        assert(a == c and b == d)
    end

    local function build(n)
        if n == 0 then
            return {n = 1}
        end
        local l, r = build(n - 1), build(n - 1)
        return {n = l.n + r.n + 1, l = l, r = r, s = "x" .. n}
    end
    for _ = 1, 30 do
        local t = build(9)
        assert(t.n == 1023 and t.l.n == 511 and t.r.r.s == "x7")
    end

    for i = 1, 30 do
        local f = load("local function f(n) if n < 2 then return " .. i .. " end return f(n - 1) + f(n - 2) end return f")()
        assert(f(15) == 987 * i)
        f = nil
        collectgarbage()
    end
end

do
    local function make(a, b, c)
        return {a = a, b = b, c = c, d = 4, e = c}
    end
    for i = 1, 3000 do
        local t = make(i, nil, i % 2 == 0 and i or nil)
        assert(t.a == i and t.b == nil and t.d == 4 and t.e == t.c)
        local n = 0
        for k, v in pairs(t) do
            assert(t[k] == v)
            n = n + 1
        end
        assert(n == (i % 2 == 0 and 4 or 2))
        t.b = i
        t.c = nil
        assert(t.b == i and next(t) ~= nil and t.c == nil)
    end
    local twice = {x = 1, x = nil, y = 2}
    assert(twice.x == nil and twice.y == 2)
    local proxy = setmetatable({z = nil}, {__index = function(_, k) return k .. "!" end, __newindex = function(t, k, v) rawset(t, k, v * 2) end})
    assert(proxy.z == "z!")
    proxy.z = 4
    assert(proxy.z == 8)

    local function powers(base, from, to)
        local s, zeros = 0.0, 0
        for k = from, to do
            local p = 0.5 ^ k + base ^ k
            s = s + p + (2 / 3) ^ k
            if p == 0 then
                zeros = zeros + 1
            end
        end
        return s, zeros
    end
    for _ = 1, 20 do
        local s, zeros = powers(0.25, 1, 3000)
        assert(s > 3.33 and s < 3.34 and zeros == 3000 - 1074)
        assert(powers(0.25, -3, 0) == 8 + 64 + 27 / 8 + 4 + 16 + 9 / 4 + 2 + 4 + 3 / 2 + 3)
    end
    local function tiny(k)
        return 0.5 ^ k
    end
    for _ = 1, 2000 do
        assert(tiny(1) == 0.5 and tiny(1074) == 0x1p-1074 and tiny(1075) == 0 and tiny(1 / 0) == 0 and tiny(-1 / 0) == 1 / 0)
        assert(tiny(0 / 0) ~= tiny(0 / 0))
    end

    local sin, cos, exp = math.sin, math.cos, math.exp
    local function mixed(n)
        local a, b, c, d, e, i0, i1 = 1.5, 2.5, 0.5, 0, 0, 7, 11
        for i = 1, n do
            local x, y = sin(i), cos(i)
            i0 = i0 + i % 3
            a = a + x * b - exp(-i)
            if i % 7 == 0 then
                b = b + y
            end
            local z = exp(-a * a) + i1
            c, d, e = c + z, d + i0, e + sin(c) * y
            i1 = i1 ~ i
        end
        return a, b, c, d, e, i0, i1
    end
    local function mixed_plain(n)
        local v = {1.5, 2.5, 0.5, 0, 0, 7, 11}
        for i = 1, n do
            local x, y = select(1, sin(i)), select(1, cos(i))
            v[6] = rawget(v, 6) + i % 3
            v[1] = rawget(v, 1) + x * rawget(v, 2) - select(1, exp(-i))
            if i % 7 == 0 then
                v[2] = rawget(v, 2) + y
            end
            local z = select(1, exp(-rawget(v, 1) * rawget(v, 1))) + rawget(v, 7)
            v[5] = rawget(v, 5) + select(1, sin(rawget(v, 3))) * y
            v[3] = rawget(v, 3) + z
            v[4] = rawget(v, 4) + rawget(v, 6)
            v[7] = rawget(v, 7) ~ i
        end
        return table.unpack(v)
    end
    local want, got = {mixed_plain(5000)}, {mixed(5000)}
    for i = 1, 7 do
        assert(want[i] == got[i], i)
    end

    local leaf, branch = {}, {}
    leaf.__index, branch.__index = leaf, branch
    function leaf:sum(best)
        if self.v > best.v then
            best.v = self.v
        end
        best.n = best.n + 1
    end
    function branch:sum(best)
        if self.bound.v <= best.v then
            best.skipped = best.skipped + 1
            return
        end
        for _, c in ipairs(self.list) do
            c:sum(best)
        end
    end
    local function grow(depth, v)
        if depth == 0 then
            return setmetatable({v = v}, leaf)
        end
        local list = {setmetatable({v = v + 0.5}, leaf)}
        for i = 1, 4 do
            list[i + 1] = grow(depth - 1, v * 3 % 101 + i)
        end
        return setmetatable({bound = {v = v % 90 + 20}, list = list}, branch)
    end
    local function sum_plain(t, best)
        if getmetatable(t) == leaf then
            best.v = math.max(best.v, t.v)
            best.n = best.n + 1
        elseif t.bound.v <= best.v then
            best.skipped = best.skipped + 1
        else
            for i = 1, #t.list do
                sum_plain(t.list[i], best)
            end
        end
    end
    for depth = 1, 5 do
        local t = grow(depth, 13)
        for i = 1, 200 do
            local x, y = {v = i % 50, n = 0, skipped = 0}, {v = i % 50, n = 0, skipped = 0}
            t:sum(x)
            sum_plain(t, y)
            assert(x.v == y.v and x.n == y.n and x.skipped == y.skipped)
        end
    end

    local function three(i)
        if i % 5 == 0 then
            return nil, i
        elseif i % 3 == 0 then
            return i, i + 0.5, "s"
        else
            return i, i + 1, i + 2, i + 3
        end
    end
    local function pick(n)
        local a, b, c = three(n)
        local d = three(n)
        local e, f, g, h, k = three(n)
        return a, b, c, d, e, f, g, h, k
    end
    for i = 1, 6000 do
        local a, b, c, d, e, f, g, h, k = pick(i)
        assert(a == d and a == e and b == f and c == g and k == nil)
        if i % 5 == 0 then
            assert(a == nil and b == i and c == nil and h == nil)
        elseif i % 3 == 0 then
            assert(a == i and b == i + 0.5 and c == "s" and h == nil)
        else
            assert(a == i and c == i + 2 and h == i + 3)
        end
        assert(select("#", three(i)) == (i % 5 == 0 and 2 or i % 3 == 0 and 3 or 4))
    end

    local out = {}
    local function put(...)
        out[#out + 1] = select("#", ...)
        return ...
    end
    local function pass(...)
        return put(...)
    end
    local function guarded(...)
        local held <close> = setmetatable({}, {__close = function() out.closed = (out.closed or 0) + 1 end})
        return put(...)
    end
    for i = 1, 2000 do
        assert(select("#", pass(i, nil, nil)) == 3 and pass(i, 2) == i and pass() == nil)
        assert(select("#", guarded(i, nil)) == 2 and guarded(i) == i)
    end
    assert(#out == 10000 and out.closed == 4000)
    local again = load(string.dump(function(...) return select("#", ...), ... end))
    assert(select("#", again(nil, 2, nil)) == 4)

    local file = assert(io.tmpfile())
    for i = 1, 3000 do
        assert(file:write(i % 10, "\n") == file)
    end
    assert(file:seek("cur") == 6000)
    local meta = getmetatable(file)
    local write = meta.__index.write
    local calls = 0
    meta.__index.write = function(f, ...)
        calls = calls + 1
        return write(f, ...)
    end
    for i = 1, 300 do
        file:write("x", i)
    end
    meta.__index.write = write
    assert(calls == 300 and not pcall(function() return file.nothing.at end))
    file:close()
    assert(not pcall(function() file:write("x") end))

    for n = 0, 60 do
        local codes = {}
        for i = 1, n do
            codes[i] = (n * i) % 256
        end
        local s = string.char(table.unpack(codes))
        assert(#s == n)
        for i = 1, n do
            assert(s:byte(i) == codes[i])
        end
        codes[n + 1] = 256
        assert(not pcall(string.char, table.unpack(codes)))
        codes[n + 1] = "65"
        assert(string.char(table.unpack(codes)):sub(-1) == "A")
    end

    local source = {"local a = {...} return function(k) local s = 0\n"}
    for i = 1, 90 do
        source[#source + 1] = "if a[" .. i .. "] then s = s + (a[" .. i .. "] == k and " .. i .. " or 1) end\n"
    end
    source[#source + 1] = "return s end"
    local cells = {}
    for i = 1, 90 do
        if i % 3 == 0 then
            cells[i] = "s"
        elseif i % 3 == 1 then
            cells[i] = i
        else
            cells[i] = false
        end
    end
    local wide = load(table.concat(source))(table.unpack(cells))
    for i = 1, 4000 do
        local k = i % 90 + 1
        local s = 60
        if k % 3 == 1 then
            s = 59 + k
        end
        assert(wide(k) == s)
    end
end

local closed = 0
local function closing(n)
    local s = 0
    for i = 1, n do
        local last
        if i % 2 == 0 then
            last = setmetatable({}, {__close = function() closed = closed + 1 end})
        end
        for k, v in next, {i}, nil, last do
            s = s + v
        end
    end
    return s
end
assert(closing(400) == 80200 and closed == 200)
assert(not pcall(function() for _ in next, {}, nil, {} do end end))

local quarters, least = {}, {n = 0.25}
for i = 1, 8 do
    quarters[i] = i / 4
end
local function least_of(n, is_long)
    local c, f = 1, 1.5
    for j = 0, n do
        for k = 1, is_long and n or 0 do
            c = c + k
        end
        for k = 1, j & 7 do
            c = c + k
            if quarters[j] and quarters[j] < f then
                f = quarters[j]
            end
        end
        for k = 1, n do
            c = c + k
            least.n = least.n + 0.5
        end
    end
    return c, f
end
for i = 1, 400 do
    local c, f = least_of(8, i % 2 == 0)
    assert(f == 0.25 and c == (i % 2 == 0 and 733 or 409))
end
assert(least.n == 0.25 + 400 * 36)
local held = 1.0
for k = 1, 3 do
    local function whole()
        if (math.floor(held) >> 70) >= math.mininteger then
            error(tostring(math.min(2, k)), 0)
        end
    end
    local _, got = pcall(whole)
    assert((k == 1 and got == "1") or (k > 1 and got:find("number has no integer representation", 1, true)))
    held = 0 / 0
end
end)()

print("ok")
