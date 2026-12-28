package.path = "test/bench/real/luacheck/src/?.lua;test/bench/real/luacheck/src/?/init.lua;" .. package.path
local luacheck = require("luacheck")

local files = {
    "test/bench/real/tl/tl.lua",
    "test/bench/real/fennel/bootstrap/fennel.lua",
    "test/bench/real/dumbparser/dumbParser.lua",
    "test/bench/real/tlc/tlc.lua",
}

local report, size
for _ = 1, REPS or 1 do
    report = luacheck.check_files(files, { std = "max" })
    size = 0
    for _, issues in ipairs(report) do
        for _, issue in ipairs(issues) do
            size = size + #luacheck.get_message(issue)
        end
    end
end
assert(report.fatals == 0)
print(report.warnings, report.errors, size)
