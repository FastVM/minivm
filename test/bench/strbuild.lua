local parts = {}
for i = 1, 1000000 do
    parts[#parts + 1] = "item" .. i
end
local s = table.concat(parts, ",")
local count = 0
for _ in s:gmatch("[^,]+") do
    count = count + 1
end
print(#s, count)
