local N = tonumber(arg[2]) or 2000000

local names = {}
for i = 1, 512 do
    names[i] = "field_" .. i
end
local text = string.rep("the quick brown fox jumps over the lazy dog ", 8)

local function walk(n)
    local t = {}
    for i = 1, n do
        t["key" .. i] = i
    end
    return function()
        local s, steps = 0, 0
        local t0 = os.clock()
        while steps < N * 4 do
            for _, v in pairs(t) do
                s = s + v
            end
            steps = steps + n
        end
        return s, (os.clock() - t0) / steps
    end
end

local function each(body)
    return function()
        local t0 = os.clock()
        local s = body()
        return s, (os.clock() - t0) / N
    end
end

local function lookup(prefix)
    local n = 110000
    local t, keys = {}, {}
    return function()
        if #keys == 0 then
            for i = 1, n do
                t["key" .. i] = i
                keys[i] = prefix .. (i * 7919 % n + 1)
            end
        end
        local t0 = os.clock()
        local s = 0
        for i = 1, N do s = s + (t[keys[i % n + 1]] or 0) end
        return s, (os.clock() - t0) / N
    end
end

local function sparse(m, body)
    return each(function() return body({}, m) end)
end

local function slices(body)
    return each(function() return body(#text - 8) end)
end

local probes = {
    {"walk190", walk(190000)},
    {"walk200", walk(200000)},
    {"walk390", walk(390000)},
    {"walk10", walk(10000)},
    {"walk12", walk(12000)},
    {"base", each(function()
        local s = 0
        for i = 1, N do s = s + (i * 7919) % 100003 * 16 end
        return s
    end)},
    {"count", each(function()
        local t = {}
        for i = 1, N do
            local k = names[i % 512 + 1]
            t[k] = (t[k] or 0) + 1
        end
        return t.field_1
    end)},
    {"count_del", each(function()
        local t = {}
        for i = 1, N do
            local k = names[i % 512 + 1]
            t[k] = (t[k] or 0) + 1
            if i % 5 == 0 then t[names[(i * 3) % 512 + 1]] = nil end
        end
        return t.field_1
    end)},
    {"head_del", each(function()
        local heads = {}
        for i = 1, 512 do heads[i] = i .. "_field" end
        local t = {}
        for i = 1, N do
            local k = heads[i % 512 + 1]
            t[k] = (t[k] or 0) + 1
            if i % 5 == 0 then t[heads[(i * 3) % 512 + 1]] = nil end
        end
        return t["1_field"]
    end)},
    {"insert", each(function()
        local n = 0
        for _ = 1, math.floor(N / 100000) do
            local t = {}
            for i = 1, 100000 do t["key" .. i] = i end
            n = n + t.key1
        end
        return n
    end)},
    {"str_hit", lookup("key")},
    {"str_miss", lookup("kez")},
    {"put", sparse(100003, function(t, m)
        for i = 1, N do t[(i * 7919) % m * 16] = i end
        return t[16]
    end)},
    {"put_90k", sparse(90001, function(t, m)
        for i = 1, N do t[(i * 7919) % m * 16] = i end
        return t[16]
    end)},
    {"put_1k", sparse(1009, function(t, m)
        for i = 1, N do t[(i * 7919) % m * 16] = i end
        return t[16]
    end)},
    {"get_1k", sparse(1009, function(t, m)
        for i = 0, m do t[i * 16] = i end
        local s = 0
        for i = 1, N do s = s + (t[(i * 7919) % m * 16] or 0) end
        return s
    end)},
    {"put_get", sparse(100003, function(t, m)
        local s = 0
        for i = 1, N do
            local k = (i * 7919) % m * 16
            t[k] = i
            s = s + (t[k - 16] or 0) % 3
        end
        return s
    end)},
    {"put_del", sparse(100003, function(t, m)
        for i = 1, N do
            t[(i * 7919) % m * 16] = i
            if i % 5 == 0 then t[(i * 31) % m * 16] = nil end
        end
        return t[16]
    end)},
    {"floats", each(function()
        local t = {}
        for i = 1, N do t[i % 64 + 0.5] = i end
        return t[10.5]
    end)},
    {"sub", slices(function(n)
        local s = 0
        for i = 1, N do s = s + #text:sub(i % n + 1, i % n + 8) end
        return s
    end)},
    {"upper", slices(function(n)
        local s = 0
        for i = 1, N do s = s + #text:sub(i % n + 1, i % n + 8):upper() end
        return s
    end)},
    {"find", slices(function(n)
        local s = 0
        for i = 1, N do
            if text:sub(i % n + 1, i % n + 8):find("o", 1, true) then s = s + 1 end
        end
        return s
    end)},
    {"char", slices(function(n)
        local s = 0
        for i = 1, N do s = s + #(string.char(65 + i % 26, 97 + i % 26) .. text:sub(i % n + 1, i % n + 8)) end
        return s
    end)},
    {"less", slices(function(n)
        local s = 0
        for i = 1, N do
            local piece = text:sub(i % n + 1, i % n + 8)
            if string.char(65 + i % 26, 97 + i % 26) .. piece < piece then s = s + 1 end
        end
        return s
    end)},
    {"fmt_ds", each(function()
        local s = 0
        for i = 1, N do s = s + #string.format("%d:%s", i, "piece") end
        return s
    end)},
    {"fmt_f", each(function()
        local s = 0
        for i = 1, N do s = s + #string.format("%.2f", i / 3) end
        return s
    end)},
    {"fmt_dsf", each(function()
        local s = 0
        for i = 1, N do s = s + #string.format("%d:%s:%5.2f", i, "piece", i / 3) end
        return s
    end)},
    {"rep", slices(function(n)
        local s = 0
        for i = 1, N do s = s + #text:sub(i % n + 1, i % n + 8):rep(3) end
        return s
    end)},
    {"rep_sep", slices(function(n)
        local s = 0
        for i = 1, N do s = s + #text:sub(i % n + 1, i % n + 8):rep(3, "-") end
        return s
    end)},
}
for _, p in ipairs(probes) do
    if arg[1] == nil or arg[1] == p[1] then
        local best = math.huge
        local first
        local s
        for _ = 1, 5 do
            local took
            s, took = p[2]()
            first = first or took
            best = math.min(best, took)
        end
        print(string.format("%-10s first %6.1f best %6.1f ns  %.6g", p[1], first * 1e9, best * 1e9, s))
    end
end
