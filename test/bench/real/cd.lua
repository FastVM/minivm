package.path = "test/bench/real/awfy/?.lua;" .. package.path
local cd = require("cd")

for _ = 1, REPS or 1 do
    assert(cd:inner_benchmark_loop(SIZE or 100))
end
print("ok")
