local names = {}
for i = 1, 512 do
    names[i] = "field_" .. i
end
local t = {}
local sparse = {}
local floats = {}
local total = 0
for i = 1, 8000000 do
    local k = names[i % 512 + 1]
    t[k] = (t[k] or 0) + 1
    local s = (i * 7919) % 100003 * 16
    sparse[s] = i
    total = total + (sparse[s - 16] or 0) % 3
    floats[i % 64 + 0.5] = i
    if i % 5 == 0 then
        t[names[(i * 3) % 512 + 1]] = nil
        sparse[(i * 31) % 100003 * 16] = nil
    end
end
local count = 0
for _, v in pairs(t) do
    count = count + v
end
print(total, count, floats[10.5])
