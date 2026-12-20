local parts = {}
for i = 1, 40 do
    parts[#parts + 1] = "local function f" .. i .. "(a, b)\n"
    parts[#parts + 1] = "    local t = {x = a, y = b, " .. i .. "}\n"
    parts[#parts + 1] = "    local s = 0\n"
    parts[#parts + 1] = "    for k = 1, 3 do s = s + k * t.x - (t[1] or 0) % 3 end\n"
    parts[#parts + 1] = "    if a > b then s = s + #tostring(t.y) elseif a == b then s = s - 1 else s = s * 2 end\n"
    parts[#parts + 1] = "    local name = 'v" .. i .. ":' .. s\n"
    parts[#parts + 1] = "    return #name + (t.z or " .. i .. ")\n"
    parts[#parts + 1] = "end\n"
end
parts[#parts + 1] = "local total = 0\n"
for i = 1, 40 do
    parts[#parts + 1] = "total = total + f" .. i .. "(" .. i .. ", " .. (i % 7) .. ")\n"
end
parts[#parts + 1] = "return total"
local source = table.concat(parts)
local total = 0
for round = 1, 1500 do
    total = total + assert(load(source .. " -- " .. round))()
end
print(total)
