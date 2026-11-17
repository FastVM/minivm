local t = {}
for i = 1, 200000 do
    t["key" .. i] = i
end
local s = 0
for _ = 1, 150 do
    for _, v in pairs(t) do
        s = s + v
    end
end
print(s)
