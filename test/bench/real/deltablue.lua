package.path = "test/bench/real/awfy/?.lua;" .. package.path
local deltablue = require("deltablue")

for _ = 1, REPS or 1 do
    assert(deltablue:inner_benchmark_loop(12000))
end
print("ok")
