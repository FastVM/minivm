local phases = {"build", "optimize", "schedule", "alloc", "emit"}
local files = {...}
assert(#files > 0, "usage: minivm --ext test/probe_opt.lua FILE.lua...")
local stats, clock, write, format, max = vm.stats, os.clock, io.stderr, string.format, math.max
local sums = {us = 0, hops = 0, compiles = 0}
print = function() end
os.exit = function() end
for _, file in ipairs(files) do
    local from, before = stats(), clock()
    if file:find("bench/suite/", 1, true) then
        arg[0] = file
        dofile("test/bench/suite/run.lua")
    else
        dofile(file)
    end
    local ran, s = (clock() - before) * 1e3, stats()
    for k, v in pairs(from) do
        s[k] = s[k] - v
    end
    local us = 0
    for _, name in ipairs(phases) do
        us = us + s["opt_" .. name .. "_ns"] / 1e3
    end
    write:write(format("%-28s %3d compiles %2d failed %5d hops %6d nodes %6d bytes %7.1f us", file, s.opt_compiles, s.opt_fails, s.opt_hops, s.opt_nodes, s.opt_bytes, us))
    for _, name in ipairs(phases) do
        write:write(format("  %s %.1f", name, s["opt_" .. name .. "_ns"] / 1e3))
    end
    write:write(format("  %.3f%% of %.0f ms\n", us / 10 / ran, ran))
    write:write(format("%-28s %6d versions %6d compiles %6d again %8.1f KB %8.1f ms  %.1f%%\n", "  first tier", s.versions, s.jit_compiles, s.jit_recompiles, s.jit_bytes / 1024, s.jit_ns / 1e6, s.jit_ns / 1e4 / ran))
    sums.us, sums.hops, sums.compiles = sums.us + us, sums.hops + s.opt_hops, sums.compiles + s.opt_compiles
end
write:write(format("total %.1f us, %.1f us per compile, %.0f ns per hop\n", sums.us, sums.us / max(sums.compiles, 1), sums.us * 1e3 / max(sums.hops, 1)))
