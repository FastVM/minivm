package.path = "test/bench/real/awfy/?.lua;" .. package.path
local havlak = require("havlak")

for _ = 1, REPS or 1 do
    assert(havlak:inner_benchmark_loop(SIZE or 15))
end
print("ok")
