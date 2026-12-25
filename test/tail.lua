local function count_down(n, acc)
    if n == 0 then
        return acc
    end
    return count_down(n - 1, acc + n)
end
assert(count_down(100000, 0) == 5000050000)

local is_odd
local function is_even(n)
    if n == 0 then
        return true
    end
    return is_odd(n - 1)
end
function is_odd(n)
    if n == 0 then
        return false
    end
    return is_even(n - 1)
end
assert(is_even(100000) and not is_even(100001) and is_odd(77777))

function g_even(n)
    if n == 0 then
        return 1
    end
    return g_odd(n - 1)
end
function g_odd(n)
    if n == 0 then
        return 0
    end
    return g_even(n - 1)
end
local evens = 0
for i = 1, 300 do
    evens = evens + g_even(i)
end
assert(evens == 150)

local function swap(a, b, n)
    if n == 0 then
        return a, b
    end
    return swap(b, a, n - 1)
end
local x, y = swap(1, 2, 31)
assert(x == 2 and y == 1)

local function shift(a, b, c, n)
    if n == 0 then
        return a + b * 10 + c * 100
    end
    return shift(b, c, a, n - 1)
end
assert(shift(1, 2, 3, 30) == 321)

local function drop(n, x)
    if n == 0 then
        return x
    end
    return drop(n - 1)
end
assert(drop(50, 5) == nil and drop(0, 5) == 5)

local function kinds(n, v)
    if n == 0 then
        return v
    end
    if n % 2 == 0 then
        return kinds(n - 1, v + 0.5)
    end
    return kinds(n - 1, v + 1)
end
assert(kinds(100, 0) == 75.0)

local function fsum(n, acc)
    if n == 0 then
        return acc
    end
    return fsum(n - 1, acc + 0.25)
end
assert(fsum(4000, 0.0) == 1000.0)

local function self_ref(f, n)
    if n == 0 then
        return "done"
    end
    return f(f, n - 1)
end
assert(self_ref(self_ref, 1000) == "done")

local function poly(f, x)
    return f(x)
end
local results = {}
for _, f in ipairs({tostring, function(v) return v * 2 end, math.floor}) do
    for _ = 1, 20 do
        poly(f, 3)
    end
    results[#results + 1] = tostring(poly(f, 3))
end
assert(table.concat(results, ",") == "3,6,3")

local depth = 0
local function hooked(n)
    depth = depth + 1
    if n == 0 then
        return depth
    end
    return hooked(n - 1)
end
assert(hooked(500) == 501)

local function tb(n)
    if n == 0 then
        return debug.traceback("t")
    end
    return tb(n - 1)
end
assert(type(tb(10)) == "string")

local upv = 0
local function bump()
    upv = upv + 1
end
local function bump_loop(n)
    if n == 0 then
        return upv
    end
    bump()
    return bump_loop(n - 1)
end
assert(bump_loop(1000) == 1000)

local function make(v)
    local self
    self = function(n, other, acc)
        if n == 0 then
            return acc
        end
        return other(n - 1, self, acc + v)
    end
    return self
end
local f1, f2 = make(1), make(1000)
assert(f1(1000, f2, 0) == 500500)
assert(f2(1001, f1, 0) == 501500)

function ga(n, acc)
    if n == 0 then
        return acc
    end
    return gb(n - 1, acc + 1)
end
function gb(n, acc)
    if n == 0 then
        return acc
    end
    return ga(n - 1, acc + 2)
end
local total = 0
for i = 1, 200 do
    total = total + ga(20, 0)
    if i == 100 then
        local old = gb
        gb = function(n, acc)
            return old(n, acc + 100)
        end
    end
    if i == 150 then
        for k = 1, 200 do
            _ENV["filler" .. k] = k
        end
    end
end
assert(total == 106000)

local function share_make(pad, scale)
    local first, second = pad, scale
    local hits = 0
    local a, b
    a = function(n, acc)
        hits = hits + 1
        if n == 0 then
            return acc
        end
        return b(n - 1, acc + first)
    end
    b = function(n, acc)
        local got = second + first
        hits = hits + 1
        if n == 0 then
            return acc
        elseif n == 37 then
            first = first + 1
        end
        return a(n - 1, acc + got)
    end
    return a, b, function() return hits, first end
end
local sa, sb, sread = share_make(1, 10)
local ta, tb = share_make(5, 0.5)
for _ = 1, 100 do
    assert(sa(20, 0) == 120 and ta(20, 0) == 105.0)
end
assert(sa(300, 0) == 1836 and tb(301, 0) == 1616.5)
local shits, sfirst = sread()
assert(shits == 100 * 21 + 301 and sfirst == 2)

local function env_make(env)
    local _ENV = env
    function pong(n, acc)
        if n == 0 then
            return acc + bias
        end
        return ping(n - 1, acc + step)
    end
    function ping(n, acc)
        if n == 0 then
            return acc
        end
        return pong(n - 1, acc + step)
    end
    return pong
end
local env_one = {bias = 1, step = 2}
local env_two = {bias = 100, step = 3}
local pong_one, pong_two = env_make(env_one), env_make(env_two)
for i = 1, 300 do
    assert(pong_one(40, 0) == 81 and pong_two(40, 0) == 220)
    if i >= 200 then
        env_two.ping = env_one.ping
        assert(pong_two(1, 0) == 3 and pong_two(2, 0) == 3 + 2 + 1)
        env_two.ping, env_two.pong = nil, nil
        pong_two = env_make(env_two)
    end
end

print("ok")
