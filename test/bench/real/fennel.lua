package.path = "test/bench/real/fennel/bootstrap/?.lua;" .. package.path
local fennel = require("fennel")

local root = "test/bench/real/fennel/src/"
fennel.path = root .. "?.fnl"

local names = { "utils", "parser", "compiler", "specials", "friend", "view", "repl", "binary" }

local sources = {}
for i, name in ipairs(names) do
    local file = assert(io.open(root .. "fennel/" .. name .. ".fnl", "rb"))
    sources[i] = file:read("*a")
    file:close()
end

local size
for _ = 1, REPS or 1 do
    size = 0
    for i, source in ipairs(sources) do
        size = size + #fennel.compileString(source, { filename = root .. "fennel/" .. names[i] .. ".fnl", allowedGlobals = false, useMetadata = false, ["compiler-env"] = _G })
    end
end
print(size)
