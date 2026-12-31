assert(1 + 2 == 3)

do
    local function get(key, ...v)
        return v[key], v.n, ...
    end
    collectgarbage("stop")
    local before = collectgarbage("count")
    for i = 1, 20000 do
        local a, n, x, y = get(2, "p", i)
        assert(a == i and n == 2 and x == "p" and y == i)
    end
    assert(collectgarbage("count") - before < 100)
    collectgarbage("restart")
    assert(get(1.0, "p") == "p" and get(0, "p") == nil and get(1.5, "p") == nil and get("n", 1, 2, 3) == 3 and get("x", 1) == nil)
    local function nested(depth, ...v)
        if depth == 0 then
            collectgarbage()
            return v[1][1]
        else
            return nested(depth - 1, {depth}) + v[1][1] + v.n
        end
    end
    assert(nested(30, {7}) == 502)
    local co = coroutine.wrap(function(...v)
        for i = 1, v.n do
            coroutine.yield(v[i][1])
            collectgarbage()
        end
        return v.n
    end)
    assert(co({5}, {6}) == 5 and co() == 6 and co() == 2)
    local dumped = load(string.dump(get))
    assert(select("#", dumped(1, "a", nil)) == 4 and dumped(1, "a") == "a")
    local function kept(...v)
        return function() return v end
    end
    assert(kept(1, 2)()[2] == 2 and kept(1, 2)().n == 2)
end

do
    local function limit(head, rep, mid, tail)
        local n = 1
        while load(head .. rep:rep(n) .. mid .. tail:rep(n)) do
            n = n + 1
        end
        return n, select(2, load(head .. rep:rep(n) .. mid .. tail:rep(n)))
    end
    local n, msg = limit("", "do ", "", "end ")
    assert(n == 198 and msg:find("^C stack overflow"))
    assert(limit("return ", "(", "1", ")") == 196 and limit("return ", "function() return ", "1", " end") == 98)
    n, msg = limit("local a", ",a", ";", "")
    assert(n == 200 and msg:find("too many local variables %(limit is 200%) in main function near ';'"))
    n, msg = limit("f(1", ",x", ")", "")
    assert(n == 254 and msg:find("too many registers %(limit is 255%) in main function near <eof>"))
end

do
    local function grow(join)
        local s = "x"
        local ok, msg = pcall(function()
            for _ = 1, 100 do
                s = join(s)
            end
        end)
        return not ok and msg == "not enough memory" and #s > 0
    end
    for _ = 1, 20 do
        assert(grow(function(s) return s .. s end))
        assert(grow(function(s) return s .. 1 .. s end))
        assert(grow(function(s) return 1 .. s .. s end))
        assert(grow(function(s) return s .. s .. setmetatable({}, {__concat = function(a) return a end}) end))
    end
end

assert(7 // 2 == 3 and -7 // 2 == -4)
assert(7 % 3 == 1 and -7 % 3 == 2 and 7 % -3 == -2)
local dv = {2, 3, 7, 64, 1000, 2147483647}
for _, x in ipairs({0, 1, 63, 64, 65, 4294967295, 4294967296, math.maxinteger, -1, -7, -64, math.mininteger}) do
    assert(x % 2 == x % dv[1] and x // 2 == x // dv[1] and x % 3 == x % dv[2] and x // 3 == x // dv[2])
    assert(x % 7 == x % dv[3] and x // 7 == x // dv[3] and x % 64 == x % dv[4] and x // 64 == x // dv[4])
    assert(x % 1000 == x % dv[5] and x // 1000 == x // dv[5] and x % 2147483647 == x % dv[6] and x // 2147483647 == x // dv[6])
end
assert(7 / 2 == 3.5)
assert(math.type(1) == "integer" and math.type(1.0) == "float")
assert(1 == 1.0 and math.type(2 ^ 2) == "float")
assert(3 & 5 == 1 and 3 | 5 == 7 and 3 ~ 5 == 6 and ~0 == -1)
assert(1 << 4 == 16 and 256 >> 4 == 16)
assert(math.maxinteger + 1 == math.mininteger)
assert("10" + 1 == 11 and "3" * "4" == 12)
assert(10 .. 20 == "1020")
do
    local function around(i, s)
        return "<" .. i .. s, "<" .. i .. ">", "" .. i .. ""
    end
    local pad = ("x"):rep(300)
    for _, i in ipairs({0, 7, -7, 10, 99, 100, 12345, math.maxinteger, math.mininteger}) do
        local text = tostring(i)
        for _, s in ipairs({"", "y", pad, pad .. pad, ("z"):rep(255 - #text), ("z"):rep(256 - #text)}) do
            local a, b, c = around(i, s)
            assert(a == table.concat({"<", text, s}) and b == table.concat({"<", text, ">"}) and c == text)
        end
    end
end

local t = {1, 2, 3, x = "a", [10] = "b"}
assert(#t == 3 and t.x == "a" and t[10] == "b")
t[#t + 1] = 4
assert(#t == 4)
local holes = {}
holes[5] = 5
holes[4] = 4
holes[4] = nil
holes[1], holes[2], holes[3] = 1, 2, 3
holes[4] = 4
holes[9] = 9
holes[9] = nil
holes[9] = -9
assert(#holes == 5 and holes[9] == -9)

local function counter()
    local n = 0
    return function()
        n = n + 1
        return n
    end
end
local c1, c2 = counter(), counter()
assert(c1() == 1 and c1() == 2 and c2() == 1)

local function va(...)
    return select("#", ...), ...
end
assert(va() == 0)
assert(select(2, va(1, nil, 3)) == 1)
assert(select("#", va(1, nil, 3)) == 4)
local packed = table.pack(va(nil, nil))
assert(packed.n == 3 and packed[1] == 2)

local sum = 0
for i = 1, 10 do
    if i % 2 == 0 then
        goto continue
    end
    sum = sum + i
    ::continue::
end
assert(sum == 25)

local fsum = 0
for x = 0.5, 2.5, 0.5 do
    fsum = fsum + x
end
assert(fsum == 7.5)

local mt = {
    __add = function(a, b) return a.v + b.v end,
    __index = function(_, k) return k .. "!" end,
    __call = function(self, x) return self.v * x end,
    __len = function() return 42 end,
    __eq = function(a, b) return a.v == b.v end,
    __lt = function(a, b) return a.v < b.v end,
    __le = function(a, b) return a.v <= b.v end,
    __concat = function(a, b) return "cat" end,
    __tostring = function(self) return "obj" .. self.v end,
}
local a = setmetatable({v = 2}, mt)
local b = setmetatable({v = 3}, mt)
assert(a + b == 5 and a.foo == "foo!" and a(5) == 10 and #a == 42)
assert(a ~= b and a < b and a <= b and not (b < a))
assert(a .. "x" == "cat" and tostring(a) == "obj2")
local twice = setmetatable({}, {__unm = function(x, y) return rawequal(x, y) end, __len = function(x, y) return rawequal(x, y) end})
assert(-twice == true and #twice == true)
assert(select(2, pcall(function() return #setmetatable({}, {__len = 3}) end)):find("attempt to call a number value (metamethod 'len')", 1, true))
local leaf = setmetatable({}, {__index = function(self, key) return key, "extra" end})
local mid = setmetatable({m = 1}, {__index = leaf})
local top = setmetatable({}, {__index = mid})
assert(top.m == 1 and top.q == "q" and select("#", top.q) == 1 and top[3] == 3)
local class = {a = 1, b = 2, c = 3, d = 4}
class.__index = class
local inst = setmetatable({}, class)
local nkeys = 0
for _ in pairs(class) do
    nkeys = nkeys + inst.a + inst.d - 4
end
assert(nkeys == 5 and inst.b == 2 and inst.zz == nil)
local seen = {}
local store = setmetatable({}, {__newindex = function(self, key, value) seen[#seen + 1] = key rawset(self, key, value * 2) end})
store.x = 1
store.x = 5
local relay = setmetatable({}, {__newindex = setmetatable({}, {__newindex = function(self, key) seen[#seen + 1] = key end})})
relay.y = 1
assert(store.x == 5 and rawget(relay, "y") == nil and #seen == 2 and seen[2] == "y")

do
    local base = {size = 1}
    local meta = {__index = base}
    local caught = 0
    local got = {}
    for i = 1, 12 do
        if i == 7 then
            base.size = "big"
        elseif i == 9 then
            meta.__newindex = function(_, key, value) caught = caught + (key == "size" and value or 100) end
        elseif i == 11 then
            base.size = nil
        end
        local obj = setmetatable({size = i}, meta)
        obj.size = nil
        got[i] = obj.size
        obj.size = i
        assert(rawget(obj, "size") == (i < 9 and i or nil))
    end
    assert(got[1] == 1 and got[6] == 1 and got[7] == "big" and got[10] == "big" and got[11] == nil and caught == 42)
    local bounds = {3, 5, 5, 3, math.maxinteger, math.mininteger}
    local count = 0
    for i = 1, 5, 2 do
        for _ = bounds[i], bounds[i + 1] do
            count = count + 1
        end
        for _ = bounds[i], bounds[i + 1], -1 do
            count = count + 10
            if count > 100 then
                break
            end
        end
    end
    assert(count == 103)
end

do
    for _, x in ipairs({1, -1, 0x123456789abcdef, math.mininteger}) do
        local n = 63
        assert(x << 63 == x << n and x >> 63 == x >> n and x << 0 == x and x >> 0 == x)
        assert(x << 64 == 0 and x >> 64 == 0 and x << -64 == 0 and x >> -64 == 0)
        assert(x << -7 == x >> 7 and x >> -7 == x << 7 and x << math.mininteger == 0 and x >> math.maxinteger == 0)
        local a, b = x, x >> 9
        a = a ~ (a << 13)
        b = (b >> 7) | b
        assert(a == x ~ x * 8192 and b == (x >> 9) | (x >> 16))
        local left = x << 5
        assert((left | left) == x * 32 and (left ~ left) == 0)
        assert((x << 2) ~ -1 == ~(x * 4) and -1 ~ (x << 2) == ~(x * 4) and (x >> 3) | 1 == 1 | (x >> 3))
    end
    for _, x in ipairs({0.0, -0.0, 0.5, -0.5, 8.0, -8.0, 7.25, -7.25, 1e-320, -1e-320, 2.0 ^ 60 + 512, -2.0 ^ 60, 1e300, -1e300}) do
        local one, eight, large = 1.0, 8.0, 2.0 ^ 36
        assert(1 / (x % 1) == 1 / (x % one) and 1 / (x % 8) == 1 / (x % eight) and 1 / (x % (2 ^ 36)) == 1 / (x % large))
    end
    assert((1 / 0) % 8 ~= (1 / 0) % 8 and (0 / 0) % 8 ~= (0 / 0) % 8)
    local function each(fns, x)
        local out = {}
        for i = 1, #fns do
            for _ = 1, 3 do
                local f = fns[i]
                local got = f(x)
                out[#out + 1] = tostring(got)
            end
        end
        return table.concat(out, " ")
    end
    local own = function(x) return x .. "!" end
    assert(each({math.sqrt, math.floor, math.type, own, math.sqrt, tostring}, 6.25) == "2.5 2.5 2.5 6 6 6 float float float 6.25! 6.25! 6.25! 2.5 2.5 2.5 6.25 6.25 6.25")
    assert(each({math.floor, math.sqrt, math.abs}, 4) == "4 4 4 2.0 2.0 2.0 4 4 4")
    local function read(t, k)
        local v = t[k]
        return v
    end
    local mixed = setmetatable({10, 20, 30, a = 1, b = "two", c = 3.5, [2.5] = "half"}, {__index = function(_, key) return key end})
    for _ = 1, 2 do
        for _, key in ipairs({1.0, 2.0, 3.0, 4.0, 2.5, 0.0, -1.0, 1e300}) do
            local want = rawget(mixed, key) or key
            assert(read(mixed, key) == want and math.type(read(mixed, key)) == math.type(want))
        end
        for _, key in ipairs({"a", "b", "c", "a", "zz"}) do
            assert(read(mixed, key) == (rawget(mixed, key) or key))
        end
        mixed[2.0] = "now a string"
        mixed[1.0] = false
        assert(mixed[2] == "now a string" and mixed[1] == false)
        mixed[2.0], mixed[1.0] = 20, 10
    end
    local function walk(iter, t, first)
        local n, last = 0, nil
        for key, value in iter, t, first do
            n = n + 1
            last = value
        end
        return n, last
    end
    local ihead = ipairs({})
    for _ = 1, 3 do
        assert(walk(next, {}) == 0 and walk(next, {a = 1, b = 2}) == 2 and walk(next, {a = 1, b = "x", c = 2.5, d = {}}) == 4)
        assert(walk(next, {1, 2, x = 3, y = 4}) == 4 and walk(next, {[100] = 1, [200] = 2, [300] = 3}) == 3)
        assert(walk(ihead, {5, 6, 7}, 0) == 3 and walk(ihead, {5, "x", 7.5}, 0) == 3 and walk(ihead, {}, 0) == 0)
        assert(select(2, walk(ihead, setmetatable({5, 6}, {__index = function(_, i) return i < 5 and -i or nil end}), 0)) == -4)
    end
    local function results(n)
        if n == 0 then
            return
        elseif n == 1 then
            return n
        elseif n == 2 then
            return n, "b"
        elseif n == 3 then
            return n, "b", 0.5
        end
        return n, "b", 0.5, true
    end
    for _ = 1, 2 do
        for n = 0, 4 do
            local a, b = results(n)
            local c, d, e = results(n)
            results(n)
            assert(a == (n > 0 and n or nil) and b == (n > 1 and "b" or nil) and c == a and d == b and e == (n > 2 and 0.5 or nil))
        end
    end
    for i = 1, 3 do
        local x, y = i + 0.5, 2.0
        local z = x * y
        assert(z + z == 4 * i + 2 and z - z == 0 and x * y - x == x and x - x * y == -x and x + x * y == 3 * x)
        x = x * y + x
        assert(x == 3 * (i + 0.5))
    end
    local flag, other
    local function which()
        if not flag and not other then
            return "neither"
        elseif flag and other then
            return "both"
        end
        return flag and "flag" or "other"
    end
    local function kept()
        local v = flag
        if v then
            return v
        end
        return other or v
    end
    local seen = {}
    for _, f in ipairs({{}, {1}, {false, 1}, {0, ""}, {nil, false}, {false, false}, {true, false}}) do
        flag, other = f[1], f[2]
        seen[#seen + 1] = which()
        assert(kept() == (flag or other or flag))
    end
    assert(table.concat(seen, " ") == "neither flag other both neither neither flag")
    local sparse = {}
    for i = 1, 200 do
        sparse[i * 16] = i
    end
    for i = 1, 200, 2 do
        sparse[i * 16] = nil
        sparse[i * 16 + 1] = nil
    end
    local count = 0
    for key, value in pairs(sparse) do
        assert(key == value * 16)
        count = count + 1
    end
    assert(count == 100 and sparse[16] == nil and sparse[32] == 2 and #sparse == 0)
    for i = 15, 1, -1 do
        sparse[i] = -i
    end
    assert(#sparse == 15)
    sparse[16] = 1
    assert(sparse[16] == 1 and (#sparse == 16 or sparse[#sparse + 1] == nil))
    sparse[16] = nil
    assert(#sparse == 15 and sparse[15] == -15)
end

do
    local function visit(t, each)
        local n = 0
        for key, value in pairs(t) do
            n = n + 1
            if each(t, key, value) then
                break
            end
        end
        return n
    end
    local function fill(t, from, to)
        for i = from, to do
            t["k" .. i] = i
        end
        return t
    end
    for _ = 1, 3 do
        local t = fill({}, 1, 90)
        assert(visit(t, function() end) == 90)
        assert(visit(t, function(_, key) t[key] = nil end) == 90 and next(t) == nil)
        fill(t, 1, 90)
        local left = 5
        assert(visit(t, function() left = left - 1 return left == 0 end) == 5)
        fill(t, 91, 95)
        assert(visit(t, function() end) == 95)
        fill(t, 96, 400)
        assert(visit(t, function() end) == 400)
        visit(t, function(_, key, value)
            assert(t[key] == value)
            t["k" .. value % 400 + 1] = nil
        end)
        local outer = 0
        visit(t, function() outer = outer + visit(t, function() end) end)
        local size = visit(t, function() end)
        assert(size > 0 and size < 400 and outer == size * size)
        local mixed = {1, 2, 3, x = 4, [50] = 5, [2.5] = 6}
        local total = 0
        assert(visit(mixed, function(_, _, value) total = total + value end) == 6 and total == 21)
        local own = setmetatable({}, {__pairs = function() return next, {a = 1, b = 2}, nil end})
        assert(visit(own, function() end) == 2)
    end
    local function name_of(s)
        if s == "alpha" then
            return 1
        elseif s == "beta" or s == "gamma" then
            return 2
        elseif s == "a key that is much too long to be interned when it is made at run time" then
            return 3
        elseif s == "" then
            return 4
        end
        return 0
    end
    local long = "a key that is much too long to be interned"
    for i = 1, 3 do
        assert(name_of("alpha") == 1 and name_of("beta") == 2 and name_of("gamma") == 2 and name_of("delta") == 0 and name_of("") == 4)
        assert(name_of("al" .. ("pha"):rep(i - i + 1)) == 1 and name_of(long .. (" when it is made at run time"):rep(1)) == 3)
        assert(name_of(long:rep(i)) == 0 and name_of(i) == 0 and name_of(nil) == 0)
    end
    local function check(value, msg)
        assert(value, msg)
        return true
    end
    for i = 1, 4 do
        assert(check(i) and check("x", "unused") and check(true))
        local fine, msg = pcall(check, false, "message " .. i)
        assert(not fine and msg:find(": message " .. i, 1, true))
        fine, msg = pcall(check, nil)
        assert(not fine and msg == "<no error object>")
    end
    local function convert(i, f)
        return i - f, f - i, i / f, f / i, i + f, f + i, i * f, f * i, i - 0.5, 0.5 - i, i / 0.25, 0.25 / i, i + 0.5, 0.5 * i
    end
    for i = 1, 3 do
        local ints, floats = {convert(i, 0.75)}, {convert(i + 0.0, 0.75)}
        assert(#ints == 14)
        for at = 1, 14 do
            assert(ints[at] == floats[at] and math.type(ints[at]) == "float")
        end
    end
    local function produce(first)
        local got = first
        while true do
            if got == nil then
                got = coroutine.yield()
            elseif got == "two" then
                got = coroutine.yield(1, 2)
            else
                got = coroutine.yield(got)
            end
        end
    end
    local step, co = coroutine.wrap(produce), coroutine.create(produce)
    for _ = 1, 3 do
        for _, value in ipairs({1, "s", 2.5, "two", true}) do
            local a, b, c = step(value)
            local fine, x, y, z = coroutine.resume(co, value)
            assert(fine and a == x and b == y and c == nil and z == nil)
            assert(value == "two" and a == 1 and b == 2 or value ~= "two" and a == value and b == nil)
        end
        assert(select("#", step()) == 0 and select("#", coroutine.resume(co)) == 1)
    end
end

local ok, err = pcall(function() error({code = 7}) end)
assert(not ok and err.code == 7)
ok, err = pcall(function() error("boom", 0) end)
assert(not ok and err == "boom")
ok, err = pcall(function() local x = nil; return x.y end)
assert(not ok and type(err) == "string")
do
    local bad = setmetatable({}, {__index = 0, __newindex = 0})
    local _, got = pcall(function() local x = bad; return x.y end)
    local _, set = pcall(function() local x = bad; x.y = 1 end)
    local _, own = pcall(function() local x = 0; return x.y end)
    assert(got:find("attempt to index a number value$") and set:find("attempt to index a number value$"))
    assert(own:find("attempt to index a number value %(local 'x'%)$"))
end
local handled = select(2, xpcall(function() error("e", 0) end, function(m) return "h:" .. m end))
assert(handled == "h:e")
local for_tb = select(2, xpcall(function(n) for _ = 1, n do end end, debug.traceback, nil))
assert(for_tb:find("bad 'for' limit", 1, true) and not for_tb:find("traceback:\n\t[C]: in ?", 1, true))
assert(select(2, load("print(1 \\ 2)")) == "[string \"print(1 \\ 2)\"]:1: ')' expected near '\\'")
assert(select(2, load("return 'a\\'b\\q'")) == "[string \"return 'a\\'b\\q'\"]:1: invalid escape sequence near ''a'b\\q'")

do
    local log = {}
    do
        local x <close> = setmetatable({}, {__close = function() log[#log + 1] = "closed" end})
        log[#log + 1] = "body"
    end
    assert(log[1] == "body" and log[2] == "closed")
end

local k <const> = 5
assert(k == 5)

local weak = setmetatable({}, {__mode = "k"})
weak[{}] = 1
collectgarbage()
assert(next(weak) == nil)

local function locals(prefix, n)
    local parts = {}
    for i = 1, n do
        parts[i] = "local " .. prefix .. i .. " = " .. i
    end
    return table.concat(parts, "\n") .. "\n"
end
assert(load(locals("a", 200)))
assert(select(2, load(locals("a", 201))):find("too many local variables", 1, true))
assert(load("do " .. locals("a", 150) .. "end " .. locals("b", 150)))
assert(load(locals("a", 150) .. "local function f() " .. locals("b", 200) .. "end " .. locals("c", 49)))
assert(select(2, load(locals("a", 150) .. "local function f() " .. locals("b", 200) .. "end " .. locals("c", 50))):find("too many local variables", 1, true))
assert(load("local function f(...) " .. locals("b", 199) .. "end"))
assert(select(2, load("local function f(...) " .. locals("b", 200) .. "end")):find("too many local variables", 1, true))

print("ok")
