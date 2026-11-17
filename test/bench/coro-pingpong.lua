local total = 0
local gen = coroutine.wrap(function()
    for i = 1, 16000000 do
        coroutine.yield(i)
    end
end)
for _ = 1, 16000000 do
    total = total + gen()
end
print(total)
