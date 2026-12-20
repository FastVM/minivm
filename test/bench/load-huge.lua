local parts = {}
for i = 1, 2000 do
    parts[#parts + 1] = "function f" .. i .. "(a, b)\n"
    parts[#parts + 1] = "    local t = {x = a, y = b, " .. i .. "}\n"
    parts[#parts + 1] = "    for k = 1, 3 do t.x = t.x + k * b - (t[1] or 0) % 3 end\n"
    parts[#parts + 1] = "    if a > b then return t.x .. 'gt' elseif a == b then return 'eq' else return t.y end\n"
    parts[#parts + 1] = "end\n"
    parts[#parts + 1] = "F[" .. i .. "] = f" .. i .. "\n"
end
local source = table.concat(parts)
F = {}
local total = 0
for round = 1, 4 do
    assert(load(source .. " -- " .. round))()
    for i = 1, 2000 do
        total = total + #tostring(F[i](i % 3, 1))
    end
end
print(total)
