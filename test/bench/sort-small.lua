local function desc(a, b)
    return a > b
end

local items = {}
local total = 0
for round = 1, 400000 do
    local n = round % 10 + 2
    for i = 1, n do
        items[i] = (i * 7919 + round) % 97
    end
    for i = #items, n + 1, -1 do
        items[i] = nil
    end
    if round % 2 == 0 then
        table.sort(items, desc)
    else
        table.sort(items)
    end
    total = total + items[1] * 3 + items[n]
end
print(total)
