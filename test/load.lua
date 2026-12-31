local function call(f, ...)
    return f(...)
end

local function tail(f, x)
    return f(x)
end

local total = 0
for i = 1, 3000 do
    local f = load("local x = ... return x + " .. i)
    assert(call(f, 1) == 1 + i)
    assert(tail(f, 2) == 2 + i)
    if i % 7 == 0 then
        local obj = setmetatable({}, {__call = load("local self, y = ... return y * " .. i)})
        assert(obj(3) == 3 * i)
    end
    if i % 11 == 0 then
        local g = load(string.dump(load("return function(a) return a - " .. i .. " end")))()
        assert(g(i) == 0)
    end
    if i % 13 == 0 then
        local co = coroutine.wrap(load("local a = coroutine.yield(1) return a + " .. i))
        assert(co() == 1)
        assert(co(5) == 5 + i)
    end
    total = total + i
    if i % 500 == 0 then
        collectgarbage()
    end
end

local keep = {}
for i = 1, 50 do
    keep[i] = load("return " .. i)
end
collectgarbage()
collectgarbage()
for i = 1, 50 do
    assert(keep[i]() == i)
    assert(call(keep[i]) == i)
end

for i = 1, 20000 do
    assert(load("return " .. i .. " * 2")() == i * 2)
end

for i = 1, 2000 do
    local line = i % 7 + 1
    local ok, msg = pcall(load(string.rep("\n", line - 1) .. "error('e', 1)", "=c" .. i))
    assert(not ok and msg == "c" .. i .. ":" .. line .. ": e", msg)
    collectgarbage()
end

local slot = {}
local function run(n)
    local s = 0
    for i = 1, n do
        s = s + slot.f(i)
    end
    return s
end
for round = 1, 60 do
    slot.f = load("local x = ... return x + " .. (round % 10))
    assert(run(300) == 45150 + 300 * (round % 10))
    collectgarbage()
    collectgarbage()
end

do
    local src = "\n\nlocal t = ... return t + 1"
    local kept = load(string.dump(load(src, "=kept")))
    local ok, msg = pcall(kept, {})
    assert(not ok and msg:find("^kept:3: "), msg)
    local bare = load(string.dump(load(src, "=kept"), true))
    assert(bare(1) == 2)
    ok, msg = pcall(bare, {})
    assert(not ok and msg:find("^%?:%?: "), msg)
    assert(next(debug.getinfo(bare, "L").activelines) == nil)
    local again = load(string.dump(bare))
    ok, msg = pcall(again, {})
    assert(not ok and msg:find("^%?:%?: "), msg)
end

do
    local function text(i, n)
        return "return " .. i .. string.rep(" ", n) .. "-- end"
    end
    for _, n in ipairs({300, 5000, 70000}) do
        local fns = {}
        for i = 1, 20 do
            fns[i] = load(text(i, n))
            load(text(-i, n), "=named")
        end
        for round = 1, 6 do
            collectgarbage(round % 2 == 0 and "collect" or "step")
            for i = 1, 200 do
                fns[0] = string.rep("x", n) .. i
            end
        end
        for i = 1, 20 do
            assert(fns[i]() == i and debug.getinfo(fns[i], "S").source == text(i, n))
            assert(load(text(-i, n), "=named")() == -i and load(text(i, n))() == i)
        end
    end
end

local function most_locals(tail)
    local names = {}
    for i = 1, 201 do
        names[i] = "local a" .. i
    end
    for n = 201, 1, -1 do
        if load(table.concat(names, " ", 1, n) .. " " .. tail) then
            return n
        end
    end
end
assert(most_locals("") == 200)
assert(most_locals("for i = 1, 2 do end") == 197)
assert(most_locals("for k in f do end") == 196)
assert(most_locals("for k, v in f do end") == 195)
assert(most_locals("for i = 1, 2 do for j = 1, 2 do end end") == 194)

print("ok")
