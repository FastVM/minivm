local N = tonumber(arg[2]) or 100000
local R = 4

local function run(key)
    local s = 0
    local insert, hit, miss = 0, 0, 0
    for _ = 1, R do
        local t = {}
        local t0 = os.clock()
        for m = 1, N do
            t[key(m)] = m
        end
        local t1 = os.clock()
        for m = 1, N do
            s = s + t[key(m)]
        end
        local t2 = os.clock()
        for m = 1, N do
            if t[key(m) + 1] ~= nil then
                s = s + 1
            end
        end
        local t3 = os.clock()
        insert = insert + (t1 - t0)
        hit = hit + (t2 - t1)
        miss = miss + (t3 - t2)
    end
    return s, insert, hit, miss
end

local probes = {
    {"offset", function() return run(function(m) return m + 1000000 end) end},
    {"stride2", function() return run(function(m) return m * 2 + 1000000 end) end},
    {"stride16", function() return run(function(m) return m * 16 end) end},
    {"stride1000", function() return run(function(m) return m * 1000 end) end},
    {"stride4096", function() return run(function(m) return m * 4096 end) end},
    {"scatter", function() return run(function(m) return m * 7919 % 1000003 * 16 end) end},
    {"negative", function() return run(function(m) return -m * 3 end) end},
}
for _, p in ipairs(probes) do
    if arg[1] == nil or arg[1] == p[1] then
        local best = math.huge
        local first
        local s
        local bi, bh, bm = math.huge, math.huge, math.huge
        for _ = 1, 5 do
            local i, h, m
            s, i, h, m = p[2]()
            local took = i + h + m
            first = first or took
            best = math.min(best, took)
            bi = math.min(bi, i)
            bh = math.min(bh, h)
            bm = math.min(bm, m)
        end
        print(string.format("%-10s first %.3f best %.3f  insert %.3f hit %.3f miss %.3f  %.6g", p[1], first, best, bi, bh, bm, s))
    end
end
