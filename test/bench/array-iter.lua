local nums, mixed = {}, {}
for i = 1, 1000 do
    nums[i] = i * 3
    if i % 2 == 0 then
        mixed[i] = i
    else
        mixed[i] = "s" .. i
    end
end
local total = 0
for _ = 1, 24000 do
    for i, v in ipairs(nums) do
        total = total + v - i
    end
    for i = 1, #mixed do
        local v = mixed[i]
        if type(v) == "number" then
            total = total + v
        else
            total = total + #v
        end
    end
    local i = #nums
    while i > 0 do
        total = total + nums[i] % 2
        i = i - 7
    end
end
print(total)
