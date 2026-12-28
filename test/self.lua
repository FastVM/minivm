local function fact(n)
    if n == 0 then
        return 1
    else
        return n * fact(n - 1)
    end
end
assert(fact(10) == 3628800)
assert(debug.getupvalue(fact, 1) == "fact" and select(2, debug.getupvalue(fact, 1)) == fact)

local function later(n)
    if n == 0 then
        return "old"
    else
        return later(n - 1)
    end
end
local first = later
assert(first(3) == "old")
later = function() return "new" end
assert(first(0) == "old" and first(3) == "new")

local function inside(n)
    local me = inside
    inside = n
    return me, inside
end
local me, value = inside(7)
assert(type(me) == "function" and value == 7 and inside == 7)

local function before(n)
    before = n
    return before
end
assert(before(8) == 8 and before == 8)

local function deep()
    local function set(v)
        deep = v
    end
    local me = deep
    set(9)
    return me, deep
end
me, value = deep()
assert(type(me) == "function" and value == 9 and deep == 9)

local function many()
    return many
end
local old = many
local other
other, many = 1, 2
assert(old() == 2 and other == 1)

local function named()
    return named
end
old = named
function named() return "other" end
assert(old() == named and named() == "other")

local function shadow(shadow)
    shadow = shadow + 1
    return shadow
end
assert(shadow(1) == 2 and shadow(1) == 2)

local function hidden(n)
    if n > 0 then
        local result = hidden(n - 1)
        local hidden = 5
        hidden = hidden + result
        return hidden
    else
        return 0
    end
end
assert(hidden(3) == 15)

local made = {}
for i = 1, 3 do
    local function loop(n)
        if n == 0 then
            return i, loop
        else
            return loop(n - 1)
        end
    end
    made[i] = loop
end
for i = 1, 3 do
    local index, self = made[i](5)
    assert(index == i and self == made[i])
end

local function indexed(t)
    t[indexed] = indexed
    return t[indexed] == indexed, {indexed}, indexed ~= nil and indexed or 1
end
local same, list, pick = indexed({})
assert(same and list[1] == indexed and pick == indexed)

local ok, msg = pcall(load("local function f() f.x = 1 end f()"))
assert(not ok and msg:find("attempt to index a function value (upvalue 'f')", 1, true))
assert(select(2, load("local function f() return f end f = 1 x = = 2")):find("unexpected symbol near '='", 1, true))
assert(select(2, load("local function f() f end")):find("syntax error near 'end'", 1, true))
assert(select(2, load("local function f() return f() end f = 1\nx = = 2")):find("]:2:", 1, true))

local function count(node)
    if node then
        return count(node.left) + count(node.right) + 1
    else
        return 0
    end
end
local function build(depth)
    if depth == 0 then
        return nil
    else
        return {left = build(depth - 1), right = build(depth - 1)}
    end
end
for _ = 1, 20 do
    assert(count(build(9)) == 511)
end

local function walk(n, ...)
    if n == 0 then
        return select("#", ...), ...
    else
        return walk(n - 1, n, ...)
    end
end
for _ = 1, 50 do
    local n, a, b = walk(20)
    assert(n == 20 and a == 1 and b == 2)
end

local function each(n)
    if n > 0 then
        coroutine.yield(n)
        each(n - 1)
        coroutine.yield(-n)
    end
end
for _ = 1, 50 do
    local s, turns = 0, 0
    for v in coroutine.wrap(function() each(12) end) do
        s = s * 2 % 9973 + v
        turns = turns + 1
    end
    assert(turns == 24)
end

local function deepen(n)
    if n == 0 then
        return 0
    else
        return deepen(n - 1) + 1
    end
end
local function grown(depth)
    local count, text = 0, "a"
    local function add(by)
        count = count + by
        text = text .. "b"
        return count
    end
    assert(add(1) == 1)
    assert(deepen(depth) == depth)
    count = count + 10
    assert(add(1) == 12 and count == 12 and text == "abb")
    return add
end
for depth = 1, 2000, 97 do
    local add = coroutine.wrap(function() coroutine.yield(grown(depth)) end)()
    assert(add(1) == 13)
    collectgarbage("step")
    assert(add(0.5) == 13.5 and add(1) == 14.5)
end

local function sink(heap, at, last)
    local child = 2 * at
    if child > last then return end
    if child < last and heap[child + 1] > heap[child] then
        child = child + 1
    end
    if heap[child] > heap[at] then
        heap[at], heap[child] = heap[child], heap[at]
        sink(heap, child, last)
    end
end
for size = 1, 300, 13 do
    local heap, x = {}, size
    for i = 1, size do
        x = x * 7919 % 10007
        heap[i] = x
    end
    for i = size // 2, 1, -1 do
        sink(heap, i, size)
    end
    for i = size, 2, -1 do
        heap[1], heap[i] = heap[i], heap[1]
        sink(heap, 1, i - 1)
    end
    for i = 2, size do
        assert(heap[i - 1] <= heap[i])
    end
end

local function levels(from)
    local n = from
    while debug.getinfo(n + 1, "f") do
        n = n + 1
    end
    return n - from
end
local seen
local function descend(t, n, stop)
    t.sum = t.sum + n
    if n == stop then
        seen = levels(1)
        return
    end
    if n > 0 then
        descend(t, n - 1, stop)
    end
end
local top = levels(1)
for i = 1, 400 do
    local t = {sum = 0}
    descend(t, 50, -1)
    assert(t.sum == 1275)
    if i % 40 == 0 then
        descend(t, 50, i // 40)
        assert(seen == top + 51 - i // 40)
        local kinds = {sum = 0.5}
        descend(kinds, 50, 3)
        assert(kinds.sum == 1272.5 and seen == top + 48)
    end
end

local function chain(node, n)
    n.count = n.count + node.value
    if node.next then
        chain(node.next, n)
    end
end
local function linked(n, bad)
    local node
    for i = 1, n do
        node = {value = i, next = node}
        if i == bad then
            node.value = {}
        end
    end
    return node
end
for _ = 1, 100 do
    local n = {count = 0}
    chain(linked(60), n)
    assert(n.count == 1830)
end
local trace
local fine, why = xpcall(chain, function(m)
    trace = debug.traceback(m, 1)
    return m
end, linked(60, 20), {count = 0})
assert(not fine and why:find("attempt to perform arithmetic on a table value (field 'value')", 1, true))
assert(select(2, trace:gsub("in upvalue 'chain'", "")) == 16 and trace:find("(skipping 23 levels)", 1, true))
for _ = 1, 3 do
    local n = {count = 0}
    local held = linked(5000)
    chain(held, n)
    assert(n.count == 12502500)
    collectgarbage()
end

local function forever(t)
    t.n = t.n + 1
    forever(t)
end
for _ = 1, 2 do
    local t = {n = 0}
    fine, why = pcall(forever, t)
    assert(not fine and why:find("stack overflow", 1, true) and t.n > 1000)
end

local function spill(t, n)
    if n == 0 then
        t.made = {n}
        return 1, 2, 3
    end
    t[n] = n
    spill(t, n - 1)
end
for _ = 1, 200 do
    local t = {}
    assert(select("#", spill(t, 30)) == 0)
    assert(t.made[1] == 0 and #t == 30)
    assert(select("#", spill(t, 0)) == 3)
end

print("ok")
