package.path = "test/bench/real/tl/?.lua;" .. package.path
local tl = require("tl")

local path = "test/bench/real/tl/tl.tl"

local size
for _ = 1, REPS or 1 do
    local env = assert(tl.new_env({ defaults = { feat_lax = "off", gen_compat = "optional", gen_target = "5.1" } }))
    local result = assert(tl.process(path, env))
    assert(#result.syntax_errors == 0)
    assert(#result.type_errors == 0)
    size = #assert(tl.generate(result.ast, "5.1", { preserve_indent = true, preserve_newlines = true }))
end
print(size)
