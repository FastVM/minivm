local total = 0
for round = 1, 15000 do
    local t = {}
    for i = 1, 200 do
        table.insert(t, (i * 7919 + round) % 1000)
    end
    table.insert(t, 1, round)
    table.insert(t, 100, round)
    total = total + table.remove(t, 50) + table.remove(t) + table.remove(t, 1)
    table.sort(t)
    total = total + t[1] + t[#t]
    table.sort(t, function(a, b)
        return a > b
    end)
    total = total + t[1] - t[#t]
    local a, b, c = table.unpack(t, 1, 3)
    total = total + a + b + c + #table.concat(t, ",", 1, 20)
    local moved = table.move(t, 1, 100, 2, {})
    total = total + #moved
end
print(total)
