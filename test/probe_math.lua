local M = 100000000

local function base()
    local x = 1.5
    local sum = 0.0
    local i = 0
    while i < M do
        x = x * 1.0000001 + 0.5
        if x > 100.0 then
            x = x / 3.0 - 1.0
        end
        if x < 10.0 then
            sum = sum + x
        else
            sum = sum - x * 0.25
        end
        i = i + 1
    end
    return sum
end

local function nolt10()
    local x = 1.5
    local sum = 0.0
    local i = 0
    while i < M do
        x = x * 1.0000001 + 0.5
        if x > 100.0 then
            x = x / 3.0 - 1.0
        end
        sum = sum - x * 0.25
        i = i + 1
    end
    return sum
end

local function nogt100()
    local x = 1.5
    local sum = 0.0
    local i = 0
    while i < M do
        x = x * 0.9999999 + 0.5
        if x < 10.0 then
            sum = sum + x
        else
            sum = sum - x * 0.25
        end
        i = i + 1
    end
    return sum
end

local function regk()
    local x = 1.5
    local sum = 0.0
    local i = 0
    local c1, c2, c3, c4, c5, c6, c7 = 1.0000001, 0.5, 100.0, 3.0, 1.0, 10.0, 0.25
    while i < M do
        x = x * c1 + c2
        if x > c3 then
            x = x / c4 - c5
        end
        if x < c6 then
            sum = sum + x
        else
            sum = sum - x * c7
        end
        i = i + 1
    end
    return sum
end

local function sum()
    local x = 1.5
    local s = 0.0
    local i = 0
    while i < M do
        x = x * 0.9999999 + 0.5
        s = s - x * 0.25
        i = i + 1
    end
    return s
end

local function sumadd()
    local x = 1.5
    local s = 0.0
    local i = 0
    while i < M do
        x = x * 0.9999999 + 0.5
        s = s + x
        i = i + 1
    end
    return s
end

local function onebr()
    local x = 1.5
    local s = 0.0
    local i = 0
    while i < M do
        x = x * 1.0000001 + 0.5
        if x > 100.0 then
            x = x / 3.0 - 1.0
        end
        s = s - x * 0.25
        i = i + 1
    end
    return s
end

local function chain()
    local x = 1.5
    local i = 0
    while i < M do
        x = x * 0.9999999 + 0.5
        i = i + 1
    end
    return x
end

local probes = {
    {"base", base},
    {"nolt10", nolt10},
    {"nogt100", nogt100},
    {"regk", regk},
    {"sum", sum},
    {"sumadd", sumadd},
    {"onebr", onebr},
    {"chain", chain},
}
for _, p in ipairs(probes) do
    if arg[1] == nil or arg[1] == p[1] then
        local best = math.huge
        local first
        local s
        for _ = 1, 5 do
            local t0 = os.clock()
            s = p[2]()
            local took = os.clock() - t0
            first = first or took
            best = math.min(best, took)
        end
        print(string.format("%-8s first %.3f best %.3f  %.6f", p[1], first, best, s))
    end
end
