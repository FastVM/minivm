assert(1 + 2 == 3)
assert(7 // 2 == 3 and -7 // 2 == -4)
assert(7 % 3 == 1 and -7 % 3 == 2 and 7 % -3 == -2)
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

local ok, err = pcall(function() error({code = 7}) end)
assert(not ok and err.code == 7)
ok, err = pcall(function() error("boom", 0) end)
assert(not ok and err == "boom")
ok, err = pcall(function() local x = nil; return x.y end)
assert(not ok and type(err) == "string")
local handled = select(2, xpcall(function() error("e", 0) end, function(m) return "h:" .. m end))
assert(handled == "h:e")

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

print("ok")
