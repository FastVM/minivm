package.path = "test/bench/real/tlc/?.lua;" .. package.path
local tlc = require("tlc")

local function read(path)
    local file = assert(io.open(path, "rb"))
    local text = file:read("*a")
    file:close()
    return text
end

local compiler = read("test/bench/real/tlc/tlc.lua")
local program = read("test/bench/real/awfy/havlak.lua")

local size
for _ = 1, REPS or 1 do
    local direct = tlc.compile(program)
    local hosted = tlc.run(compiler).compile(program)
    assert(hosted == direct)
    size = #hosted
end
print(size)
