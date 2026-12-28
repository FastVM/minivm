package.path = "test/bench/real/dumbparser/?.lua;" .. package.path
local parser = require("dumbParser")

local file = assert(io.open("test/bench/real/fennel/bootstrap/fennel.lua", "rb"))
local source = file:read("*a")
file:close()

local size
for _ = 1, REPS or 1 do
    local ast = assert(parser.parse(source, "fennel.lua"))
    parser.minify(ast, true)
    size = #assert(parser.toLua(ast))
end
print(size)
