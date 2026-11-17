local total = 0
local i = 0
while i < 18000000 do
    local s = "k" .. tostring(i % 1000) .. ":" .. tostring(i % 13)
    total = total + #s
    i = i + 1
end
print(total)
