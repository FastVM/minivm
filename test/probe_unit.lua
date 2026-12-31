local N = tonumber(arg[1]) or 2000
local ROUNDS = tonumber(arg[2]) or 1
local MAPS = tonumber(arg[3])

local function status(field)
    for line in io.lines("/proc/self/status") do
        local kb = line:match("^" .. field .. ":%s+(%d+)")
        if kb then
            return tonumber(kb)
        end
    end
end

local function maps(least)
    local name = "?"
    local size = 0
    for line in io.lines("/proc/self/smaps") do
        local lo, hi, rest = line:match("^(%x+)%-(%x+) %S+ %S+ %S+ %S+%s*(.*)$")
        if lo then
            size = (tonumber(hi, 16) - tonumber(lo, 16)) // 1024
            name = rest ~= "" and rest or "[anon]"
        else
            local kb = tonumber(line:match("^Rss:%s+(%d+) kB"))
            if kb and kb >= least then
                print(string.format("           %7d kB of %7d kB  %s", kb, size, name))
            end
        end
    end
end

local parts = {}
for i = 1, N do
    parts[#parts + 1] = "function f" .. i .. "(a, b)\n"
    parts[#parts + 1] = "    local t = {x = a, y = b, " .. i .. "}\n"
    parts[#parts + 1] = "    for k = 1, 3 do t.x = t.x + k * b - (t[1] or 0) % 3 end\n"
    parts[#parts + 1] = "    if a > b then return t.x .. 'gt' elseif a == b then return 'eq' else return t.y end\n"
    parts[#parts + 1] = "end\n"
    parts[#parts + 1] = "F[" .. i .. "] = f" .. i .. "\n"
end
local source = table.concat(parts)
parts = nil
F = {}
collectgarbage()
local before = status("VmRSS")
print(string.format("%-10s rss %7d kB  peak %7d kB", "start", before, status("VmHWM")))

local function report(stage)
    local now = status("VmRSS")
    print(string.format("%-10s rss %7d kB  %+7d kB  peak %7d kB  %6.2f bytes per source byte", stage, now, now - before, status("VmHWM"), (now - before) * 1024 / #source))
    if vm then
        local stats = vm.stats()
        print(string.format("%-10s held %6d kB  used %7d kB  heap %6d kB  versions %d", stage, stats.unit_bytes // 1024, stats.unit_used // 1024, stats.heap_bytes // 1024, stats.versions))
    end
    if MAPS then
        maps(MAPS)
    end
end

for round = 1, ROUNDS do
    local chunk = assert(load(source .. " -- " .. round))
    report("loaded")
    chunk()
    report("defined")
    for i = 1, N do
        F[i](i % 3, 1)
    end
    report("called")
end
