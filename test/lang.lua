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
