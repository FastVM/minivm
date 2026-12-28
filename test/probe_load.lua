local R = tonumber(arg[2]) or 300

local function build(n, head, body, tail)
    local parts = {}
    for i = 1, n do
        parts[#parts + 1] = (head:gsub("@", i))
        for _, line in ipairs(body) do
            parts[#parts + 1] = (line:gsub("@", i))
        end
        parts[#parts + 1] = "end\n"
    end
    parts[#parts + 1] = "local total = 0\n"
    for i = 1, n do
        parts[#parts + 1] = (tail:gsub("@", i))
    end
    parts[#parts + 1] = "return total"
    return table.concat(parts)
end

local head = "local function f@(a, b)\n"
local tail = "total = total + f@(@, 3)\n"
local new = "    local t = {x = a, y = b, @}\n"
local loop = "    for k = 1, 3 do s = s + k * t.x - (t[1] or 0) % 3 end\n"
local test = "    if a > b then s = s + #tostring(t.y) elseif a == b then s = s - 1 else s = s * 2 end\n"
local name = "    local name = 'v@:' .. s\n"
local sum = "    local s = 0\n"

local probes = {
    {"full", build(40, head, {new, sum, loop, test, name, "    return #name + (t.z or @)\n"}, tail)},
    {"empty", build(40, head, {"    return @\n"}, tail)},
    {"new", build(40, head, {new, "    return @\n"}, tail)},
    {"get", build(40, head, {new, "    return t.x + t.y + t.x + t.y\n"}, tail)},
    {"loop", build(40, head, {new, sum, loop, "    return s\n"}, tail)},
    {"test", build(40, head, {new, sum, test, "    return s\n"}, tail)},
    {"name", build(40, head, {sum, name, "    return #name\n"}, tail)},
    {"tiny", "return 1 + 1"},
}
collectgarbage("stop")
for _, p in ipairs(probes) do
    if arg[1] == nil or arg[1] == p[1] then
        local rounds, batch = R, 1
        if p[1] == "tiny" then
            rounds, batch = R * 100, 100
        end
        local best = {math.huge, math.huge, math.huge, math.huge}
        for _ = 1, 5 do
            local took = {0, 0, 0, 0}
            for round = 1, rounds do
                local source = p[2] .. " -- " .. round
                local t0 = os.clock()
                local fn = load(source)
                local t1 = os.clock()
                fn()
                local t2 = os.clock()
                fn()
                local t3 = os.clock()
                fn = nil
                local t4 = t3
                if round % batch == 0 then
                    collectgarbage("step", 0)
                    t4 = os.clock()
                end
                took[1], took[2], took[3], took[4] = took[1] + (t1 - t0), took[2] + (t2 - t1), took[3] + (t3 - t2), took[4] + (t4 - t3)
            end
            for i = 1, 4 do
                best[i] = math.min(best[i], took[i] * 1e6 / rounds)
            end
        end
        print(string.format("%-6s %6d bytes  load %7.2f first %7.2f again %7.2f collect %7.2f us", p[1], #p[2], table.unpack(best)))
    end
end
