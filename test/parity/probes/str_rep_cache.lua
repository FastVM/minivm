local out = {}
for r = 1, 400 do
    local src = string.char(97 + r % 26) .. string.char(65 + r % 7)
    local a = string.rep(src, r % 5 + 2)
    local b = string.rep(src, r % 5 + 2)
    out[#out + 1] = a .. ":" .. tostring(a == b)
    if r % 50 == 0 then
        collectgarbage()
    end
    if r % 77 == 0 then
        collectgarbage("step")
    end
end
print(#out, out[1], out[2], out[200], out[399], out[400])
local seen = {}
for r = 1, 200 do
    local s = string.rep("xy", r % 17)
    seen[s] = (seen[s] or 0) + 1
end
local keys = {}
for k, v in pairs(seen) do
    keys[#keys + 1] = #k .. "=" .. v
end
table.sort(keys)
print(table.concat(keys, " "))
print(string.rep("ab", 16), #string.rep("ab", 17), string.rep("", 3), string.rep("z", 0), string.rep("z", -1))
