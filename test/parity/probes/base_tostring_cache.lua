local out = {}
local seen = {}
for r = 1, 3000 do
    local v = (r * 37) % 1500 - 200
    local s = tostring(v)
    local t = "n" .. v
    seen[s] = (seen[s] or 0) + 1
    out[#out + 1] = s .. "/" .. t
    if r % 400 == 0 then
        collectgarbage()
    end
end
local keys = 0
for k, n in pairs(seen) do
    keys = keys + n * #k
end
print(#out, keys, out[1], out[500], out[3000], tostring(0), tostring(1023), tostring(1024), tostring(-1), tostring(math.maxinteger))
print(tostring(5) == "5", tostring(5) .. "x", #tostring(1000))
