local function check(t, shadow, label)
    local n = 0
    for k, v in pairs(t) do
        assert(shadow[tostring(k)] == v, label)
        n = n + 1
    end
    for _, v in pairs(shadow) do
        n = n - 1
    end
    assert(n == 0, label .. ": " .. n)
    local len = #t
    assert(len == 0 or t[len] ~= nil, label)
    assert(t[len + 1] == nil, label)
    for i = -3, 70 do
        assert(t[i] == shadow[tostring(i)], label)
    end
end

local seed = 1
local function rand(n)
    seed = seed * 16807 % 2147483647
    return seed % n
end

local values = {
    int = function(i) return i * 3 end,
    float = function(i) return i + 0.5 end,
    bool = function(i) return i % 3 == 0 end,
    string = function(i) return "v" .. i end,
    mixed = function(i)
        if i % 2 == 0 then
            return i
        else
            return {i}
        end
    end,
}

local orders = {
    up_from_two = function(i) return i + 1 end,
    up_from_zero = function(i) return i - 1 end,
    up_from_negative = function(i) return i - 4 end,
    down = function(i, n) return n - i + 1 end,
    odd = function(i) return i * 2 - 1 end,
    every_third = function(i) return i * 3 end,
    random = function(_, n) return rand(2 * n) end,
    far = function(i) return (1 << 31) - 8 + i end,
    huge = function(i) return math.maxinteger - i end,
}

for order, key in pairs(orders) do
    for kind, value in pairs(values) do
        for _, n in ipairs({1, 2, 3, 4, 7, 20, 65}) do
            local label = order .. " " .. kind .. " " .. n
            local t, shadow = {}, {}
            for i = 1, n do
                local k = key(i, n)
                local v = value(i)
                t[k] = v
                shadow[tostring(k)] = v
                if i % 5 == 0 then
                    t["s" .. i] = i
                    shadow["s" .. i] = i
                end
            end
            check(t, shadow, label)
            for i = 1, 6 do
                t[i] = i
                shadow[tostring(i)] = i
            end
            check(t, shadow, label .. " filled")
            for k in pairs(t) do
                if rand(2) == 0 then
                    t[k] = nil
                    shadow[tostring(k)] = nil
                end
            end
            check(t, shadow, label .. " cleared")
            for i = 1, n do
                local v = value(i)
                t[i] = v
                shadow[tostring(i)] = v
            end
            check(t, shadow, label .. " refilled")
        end
    end
end

local function sieve(n)
    local p, count = {}, 0
    for i = 2, n do
        p[i] = true
    end
    for i = 2, n do
        if p[i] then
            count = count + 1
            for k = i + i, n, i do
                p[k] = false
            end
        end
    end
    return count
end
assert(sieve(10000) == 1229)

local function zero_based(n)
    local t, sum = {}, 0
    for i = 0, n - 1 do
        t[i] = i * 2
    end
    for i = 0, n - 1 do
        sum = sum + t[i]
    end
    return sum, #t, t[-1], t[n]
end
for _ = 1, 50 do
    local sum, len, before, after = zero_based(1000)
    assert(sum == 999000 and len == 999 and before == nil and after == nil)
end

local proxy = setmetatable({}, {__index = function(_, k) return -k end})
for i = 2, 40 do
    proxy[i] = i
end
for _ = 1, 50 do
    assert(proxy[0] == 0 and proxy[1] == -1 and proxy[2] == 2 and proxy[40] == 40 and proxy[41] == -41)
end

local function get(t, k)
    return t[k]
end
local function set(t, k, v)
    t[k] = v
end
local function bump(t, k)
    t[k] = t[k] + 1
    return t[k]
end

for kind, value in pairs(values) do
    local t, shadow = {}, {}
    for i = 1, 300 do
        local v = value(i)
        set(t, i / 1, v)
        shadow[tostring(i)] = v
    end
    for i = 1, 300 do
        assert(get(t, i / 1) == shadow[tostring(i)], kind)
        assert(get(t, i + 0.5) == nil, kind)
        assert(math.type(next(t)) == "integer", kind)
    end
    assert(#t == 300, kind)
    for i = 1, 300 do
        set(t, i + 0.25, i)
        set(t, i / 1, "s" .. i)
    end
    for i = 1, 300 do
        assert(get(t, i + 0.25) == i and get(t, i / 1) == "s" .. i and t[i] == "s" .. i, kind)
    end
    assert(get(t, 0.0) == nil and get(t, -0.0) == nil and get(t, -1.0) == nil and get(t, 301.0) == nil, kind)
    assert(get(t, 0 / 0) == nil and get(t, 1 / 0) == nil and get(t, -1 / 0) == nil and get(t, 2.0 ^ 63) == nil and get(t, -2.0 ^ 63) == nil, kind)
    assert(not pcall(set, t, 0 / 0, 1), kind)
    set(t, -0.0, "zero")
    assert(t[0] == "zero" and get(t, 0.0) == "zero", kind)
    set(t, 300.0, nil)
    assert(#t == 299 and get(t, 300.0) == nil, kind)
end

local counts = {}
for i = 1, 50 do
    counts[i] = 0
end
for _ = 1, 20 do
    for i = 1, 50 do
        bump(counts, i / 1)
    end
end
counts[7] = 0.5
for i = 1, 50 do
    local want = 21
    if i == 7 then
        want = 1.5
    end
    assert(bump(counts, i / 1) == want)
end

local guarded = setmetatable({1, 2, 3}, {__index = function(_, k) return k end, __newindex = function(t, k, v) rawset(t, k, v * 2) end})
for _ = 1, 100 do
    assert(get(guarded, 2.0) == 2 and get(guarded, 9.0) == 9 and get(guarded, 9.5) == 9.5)
end
set(guarded, 4.0, 5)
set(guarded, 1.0, 5)
assert(guarded[4] == 10 and guarded[1] == 5)

local function fallback(t, i)
    return t[i] or -1
end
local sparse = {}
for i = 1, 400 do
    assert(fallback(sparse, i) == -1)
end
for i = -5, 400 do
    sparse[i] = i
end
for i = -5, 400 do
    assert(fallback(sparse, i) == i)
end
assert(fallback(sparse, 401) == -1 and fallback(sparse, -6) == -1)
local chained = setmetatable({}, {__index = sparse})
for i = 1, 400 do
    assert(fallback(chained, i) == i)
end

local function first_or(t)
    return t[1] or "none"
end
for _ = 1, 100 do
    assert(first_or({}) == "none")
end
assert(first_or({5}) == 5 and first_or(setmetatable({}, {__index = {6}})) == 6)

local function refill(t, n, by)
    for i = 1, n do
        t[i] = i * by
    end
end
for _, n in ipairs({1, 3, 4, 7, 8, 9, 100}) do
    local flips = {}
    for i = 1, n do
        flips[i] = i
    end
    for round = 1, 80 do
        refill(flips, n, 0.5)
        assert(flips[1] == 0.5 and flips[n] == n * 0.5 and #flips == n)
        refill(flips, n, round)
        assert(flips[1] == round and flips[n] == n * round and #flips == n)
        flips[n + 1] = "last"
        assert(flips[n] == n * round and flips[n + 1] == "last")
        flips[n + 1] = nil
    end
end

local function filled(n, value, extra)
    local t = {}
    for i = 1, n do
        t[i] = value(i)
    end
    if extra then
        t.x = 1
        t.y = 2
    end
    return t
end
local function pop(t)
    local n = #t
    local v = t[n]
    t[n] = nil
    return v
end
for kind, value in pairs(values) do
    for _, n in ipairs({1, 3, 4, 5, 8, 100}) do
        for _, take in ipairs({pop, table.remove}) do
            local t, stack = {}, {}
            local height = 0
            for step = 1, 600 do
                if height == 0 or (height < n and rand(5) > 1) then
                    height = height + 1
                    local v = value(step)
                    t[#t + 1] = v
                    stack[height] = v
                else
                    assert(take(t) == stack[height], kind)
                    height = height - 1
                end
                assert(#t == height and t[height + 1] == nil and t[height] == stack[height], kind)
            end
            while height > 0 do
                assert(take(t) == stack[height], kind)
                height = height - 1
            end
            assert(#t == 0 and next(t) == nil and t[1] == nil, kind)
            t[1] = "other"
            t[2] = 5
            assert(#t == 2 and t[1] == "other" and t[2] == 5 and t[3] == nil, kind)
        end

        for _, extra in ipairs({false, true}) do
            local t, seen = filled(n, value, extra), 0
            for k in pairs(t) do
                t[k] = nil
                seen = seen + 1
            end
            assert(next(t) == nil and seen == n + (extra and 2 or 0), kind)
            t, seen = filled(n, value, extra), 0
            for k, v in pairs(t) do
                if k == n then
                    for i = n, 1, -1 do
                        t[i] = nil
                    end
                end
                seen = seen + 1
            end
            assert(#t == 0 and seen == n + (extra and 2 or 0), kind)
            t, seen = filled(n, value, extra), 0
            for k, v in next, t do
                if k == n then
                    t[n] = nil
                    t[1] = nil
                end
                seen = seen + 1
            end
            assert(t[n] == nil and t[1] == nil and seen == n + (extra and 2 or 0), kind)
        end

        local t = filled(n, value)
        for i = n, 1, -1 do
            t[i] = nil
            assert(#t == i - 1 and t[i] == nil, kind)
        end
        for i = 1, n do
            t[i] = i / 2
        end
        assert(#t == n and t[n] == n / 2, kind)
        t[n] = nil
        t[n + 1] = "far"
        assert(t[n + 1] == "far" and t[n] == nil, kind)
        t[n] = "near"
        assert(#t == n + 1 and t[n] == "near" and t[n + 1] == "far", kind)
    end
end

local function shrink(t, u, n)
    local s = 0
    for i = 1, n do
        if i % 2 == 0 then
            u[#u] = nil
        end
        t[i] = i
        s = s + (t[n] or 0)
    end
    return s
end
for _ = 1, 60 do
    local t = filled(40, values.int)
    assert(shrink(t, {}, 40) == 120 * 39 + 40 and #t == 40)
    t = filled(40, values.int)
    local plain = {}
    for i = 1, 40 do
        plain["k" .. i] = i * 3
    end
    local top = 40
    for i = 1, 40 do
        if i % 2 == 0 then
            plain["k" .. top] = nil
            top = top - 1
        end
        plain["k" .. i] = i
        if i == top + 1 then
            top = i
        end
    end
    shrink(t, t, 40)
    assert(#t == top)
    for i = 1, 40 do
        assert(t[i] == plain["k" .. i])
    end
end

local function drop_last(t)
    t[#t] = nil
end
local function through_call(t, n)
    for i = 1, n do
        if i == 20 then
            pcall(drop_last, t)
        end
        t[i] = i + 1
    end
end
for _ = 1, 60 do
    local t = filled(40, values.int)
    through_call(t, 40)
    assert(#t == 40 and t[40] == 41 and t[39] == 40)
end
local function from_two(n, value, make)
    local t = make(n)
    for i = 2, n do
        t[i] = value(i)
    end
    return t
end
local function count_from(t, first, last)
    local n, nils = 0, 0
    for i = first, last do
        local v = t[i]
        if v == nil then
            nils = nils + 1
        elseif v then
            n = n + 1
        end
    end
    return n, nils
end
local function store_from(t, first, last, value)
    for i = first, last do
        t[i] = value
    end
end
local function sum_of(t, first, last)
    local s = 0
    for i = first, last do
        s = s + t[i]
    end
    return s
end
local makers = {
    function() return {} end,
    function(n) return table.create and table.create(n) or {} end,
}
for _, make in ipairs(makers) do
    for _, kind in ipairs({"int", "float", "bool", "string", "mixed"}) do
        local value = values[kind]
        for _, n in ipairs({2, 3, 4, 5, 9, 300}) do
            for round = 1, 12 do
                local label = kind .. " " .. n
                local t = from_two(n, value, make)
                assert(t[1] == nil and t[2] == value(2) == (kind ~= "mixed" or 2 % 2 == 0) and t[n + 1] == nil, label)
                assert(next(t) ~= 1 and select("#", table.unpack(t, 1, 2)) == 2 and select(1, table.unpack(t, 1, 2)) == nil, label)
                local seen = 0
                for k, v in pairs(t) do
                    assert(k ~= 1 and v == t[k], label)
                    seen = seen + 1
                end
                assert(seen == n - 1, label)
                for _ in ipairs(t) do
                    error(label)
                end
                local _, nils = count_from(t, 1, n)
                assert(nils == 1 and select(2, count_from(t, 2, n)) == 0 and select(2, count_from(t, 0, n + 1)) == 3, label)
                if kind == "int" or kind == "float" then
                    local want = 0
                    for i = 2, n do
                        want = want + value(i)
                    end
                    assert(sum_of(t, 2, n) == want and not pcall(sum_of, t, 1, n), label)
                end
                if round % 4 == 0 then
                    store_from(t, 1, n, value(2))
                    assert(#t == n and t[1] == t[2] and select(2, count_from(t, 1, n)) == 0, label)
                elseif round % 4 == 1 then
                    t[1] = "first"
                    assert(#t == n and t[1] == "first" and t[n] ~= nil, label)
                elseif round % 4 == 2 then
                    for i = n, 1, -1 do
                        t[i] = nil
                        assert(t[i] == nil and select(2, count_from(t, 1, n)) == n - i + (i > 1 and 2 or 1), label)
                    end
                    assert(next(t) == nil and #t == 0, label)
                    t[1] = value(4)
                    assert(#t == 1 and next(t) == 1, label)
                else
                    t[n // 2 + 1] = nil
                    t[1] = nil
                    collectgarbage("step")
                    store_from(t, 2, n, 7)
                    local left, gone = count_from(t, 1, n)
                    assert(t[1] == nil and t[n] == 7 and left == n - 1 and gone == 1, label .. " " .. tostring(t[1]) .. " " .. tostring(t[n]) .. " " .. left .. " " .. gone .. " round " .. round)
                    table.insert(t, 9)
                    assert(t[1] ~= nil or t[n + 1] == 9, label)
                end
            end
        end
    end
end
for round = 1, 300 do
    local t = from_two(300, values.float, makers[1])
    assert(select(2, count_from(t, 1, 300)) == 1)
    for i = 300, 1, -1 do
        t[i] = nil
    end
    assert(select(2, count_from(t, 1, 300)) == 300 and #t == 0)
    t[1] = round
    assert(#t == 1 and select(2, count_from(t, 1, 300)) == 299)
end
for round = 1, 200 do
    local shapes = {filled(60, values.int), from_two(60, values.int, makers[1 + round % 2]), from_two(60, values.float, makers[1]), from_two(60, values.mixed, makers[1])}
    for i, t in ipairs(shapes) do
        store_from(t, 2, 60, round)
        assert(sum_of(t, 2, 60) == 59 * round and t[1] == (i == 1 and 3 or nil))
    end
end
do
    local open = from_two(200, values.int, makers[1])
    for i = 201, 5000 do
        open[i] = i * 3
    end
    assert(open[1] == nil and sum_of(open, 2, 5000) == 3 * (5000 * 5001 // 2 - 1))
end
assert(not pcall(next, {10, 20}, 3) and not pcall(next, {}, 1))

print("ok")
