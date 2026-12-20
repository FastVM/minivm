local total = 0
for i = 1, 3000000 do
    local s = tostring(i)
    total = total + #s + tonumber(s) % 7
    local f = i / 8
    total = total + math.floor(f) + f // 1 + i % 13 + math.tointeger(i * 2.0) % 3
    if i % 4 == 0 then
        total = total + #(i .. "") + #tostring(f) + tonumber("0x" .. (i % 255)) + ("10" + i) % 2
        total = total + math.max(i, 5, f) % 3 + math.abs(-i) % 2 + (math.type(f) == "float" and 1 or 0)
    end
end
print(total)
