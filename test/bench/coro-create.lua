local function range(n)
    return coroutine.wrap(function()
        for i = 1, n do
            coroutine.yield(i)
        end
    end)
end

local total = 0
for round = 1, 1000000 do
    for v in range(round % 6 + 2) do
        total = total + v
    end
    local co = coroutine.create(function(a, b)
        local c = coroutine.yield(a + b)
        return c * 2
    end)
    local _, x = coroutine.resume(co, round, 1)
    local _, y = coroutine.resume(co, x)
    total = total + y % 5
    if coroutine.status(co) == "dead" then
        total = total + 1
    end
end
print(total)
