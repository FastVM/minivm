local co = coroutine.create(function(a, b)
    local c = coroutine.yield(a + b)
    local d, e = coroutine.yield(c * 2)
    return d + e
end)
local ok, v = coroutine.resume(co, 1, 2)
assert(ok and v == 3 and coroutine.status(co) == "suspended")
ok, v = coroutine.resume(co, 10)
assert(ok and v == 20)
ok, v = coroutine.resume(co, 3, 4)
assert(ok and v == 7 and coroutine.status(co) == "dead")
ok, v = coroutine.resume(co)
assert(not ok and type(v) == "string")

local gen = coroutine.wrap(function()
    for i = 1, 3 do
        coroutine.yield(i)
    end
end)
assert(gen() == 1 and gen() == 2 and gen() == 3)

local failing = coroutine.create(function() error("inside", 0) end)
ok, v = coroutine.resume(failing)
assert(not ok and v == "inside")

local main, is_main = coroutine.running()
assert(type(main) == "thread" and is_main)
assert(not coroutine.isyieldable())

local nested = coroutine.wrap(function()
    local inner = coroutine.wrap(function()
        coroutine.yield("inner")
        return "inner done"
    end)
    coroutine.yield(inner())
    coroutine.yield(inner())
    return "outer done"
end)
assert(nested() == "inner" and nested() == "inner done" and nested() == "outer done")

local closer = coroutine.create(function()
    local x <close> = setmetatable({}, {__close = function() _G.closed_by_close = true end})
    coroutine.yield()
end)
coroutine.resume(closer)
assert(coroutine.close(closer) and _G.closed_by_close)

local total = 0
local pinger = coroutine.wrap(function()
    for i = 1, 1000 do
        coroutine.yield(i)
    end
end)
for _ = 1, 1000 do
    total = total + pinger()
end
assert(total == 500500)

print("ok")
