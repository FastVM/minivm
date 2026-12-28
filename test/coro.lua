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

local closed = {}
local function closing(tag)
    return setmetatable({}, {__close = function(_, e) closed[#closed + 1] = tag .. ":" .. tostring(e) end})
end
local parked = coroutine.create(function() local a <close> = closing("parked") coroutine.yield() end)
coroutine.resume(parked)
local broken = coroutine.create(function() local b <close> = closing("broken") error("boom", 0) end)
coroutine.resume(broken)
local lost = coroutine.create(function() local c <close> = closing("lost") coroutine.yield() end)
coroutine.resume(lost)
lost = nil
collectgarbage()
collectgarbage()
assert(coroutine.close(parked) and select(2, coroutine.close(broken)) == "boom")
assert(#closed == 2 and closed[1] == "parked:nil" and closed[2] == "broken:boom")
local before = collectgarbage("count")
for _ = 1, 2000 do
    coroutine.resume(coroutine.create(function() local d <close> = closing("dropped") error("e") end))
end
collectgarbage()
assert(collectgarbage("count") < before + 100)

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

local function echo(...)
    local a, b = ...
    while true do
        a, b = coroutine.yield(a, b)
    end
end
local function silent()
    while true do
        coroutine.yield()
    end
end
local function one(v)
    while v ~= "stop" do
        v = coroutine.yield(v)
    end
    return "stopped"
end
for _ = 1, 3 do
    local two, none, single = coroutine.create(echo), coroutine.create(silent), coroutine.create(one)
    local count = 0
    for i = 1, 500 do
        local ok1, a, b = coroutine.resume(two, i, "s")
        assert(ok1 == true and a == i and b == "s")
        local ok2, x = coroutine.resume(two, i)
        assert(ok2 == true and x == i)
        local ok3, y = coroutine.resume(none)
        assert(ok3 == true and y == nil)
        local ok4, z = coroutine.resume(single, i / 2)
        assert(ok4 == true and z == i / 2)
        coroutine.resume(single, i)
        if coroutine.resume(single, {}) then
            count = count + 1
        end
        local ok5, p, q, r = coroutine.resume(single, "t")
        assert(ok5 == true and p == "t" and q == nil and r == nil)
        assert(select("#", coroutine.resume(none)) == 1)
        assert(select("#", coroutine.resume(two, 1)) == 3)
    end
    assert(count == 500)
    local fine, last = coroutine.resume(single, "stop")
    assert(fine and last == "stopped" and coroutine.status(single) == "dead")
end

local function drive(thread, n)
    local sum, ended, message = 0, 0, nil
    for i = 1, n do
        local good, got = coroutine.resume(thread, i)
        if good and got then
            sum = sum + got
        elseif not good then
            ended = ended + 1
            message = got
        end
    end
    return sum, ended, message
end
local function doubling(limit, fails)
    return coroutine.create(function(v)
        for _ = 1, limit do
            v = coroutine.yield(v * 2)
        end
        if fails then
            error("failed", 0)
        end
    end)
end
local sum, ended, message = drive(doubling(1000), 1000)
assert(sum == 1001000 and ended == 0)
sum, ended, message = drive(doubling(600), 1000)
assert(sum == 360600 and ended == 399 and message == "cannot resume dead coroutine")
sum, ended, message = drive(doubling(600, true), 601)
assert(sum == 360600 and ended == 1 and message == "failed")

local both = coroutine.create(echo)
local wrapped = coroutine.wrap(function(v)
    while true do
        local good, got = coroutine.resume(both, v)
        assert(good)
        v = coroutine.yield(got)
    end
end)
for i = 1, 1000 do
    assert(wrapped(i) == i)
end

local switching
local function by_either(v)
    while true do
        v = coroutine.yield(v)
    end
end
switching = coroutine.wrap(by_either)
local threads = {coroutine.create(by_either), coroutine.create(by_either)}
for i = 1, 1000 do
    local good, got = coroutine.resume(threads[i % 2 + 1], i)
    assert(good and got == i and switching(-i) == -i)
end

local itself
itself = coroutine.create(function()
    for _ = 1, 300 do
        local good, why = coroutine.resume(itself)
        assert(not good and why == "cannot resume non-suspended coroutine")
        coroutine.yield()
    end
end)
for _ = 1, 300 do
    assert(coroutine.resume(itself))
end

print("ok")
