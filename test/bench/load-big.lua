local parts = {}
for i = 1, 60 do
    parts[#parts + 1] = "local function f" .. i .. "(a, b)\n"
    parts[#parts + 1] = "    local t = {x = a, y = b, " .. i .. "}\n"
    parts[#parts + 1] = "    for k = 1, " .. i .. " do t.x = t.x + k * b - (t[1] or 0) % 3 end\n"
    parts[#parts + 1] = "    if a > b then return t.x .. 'gt' elseif a == b then return 'eq' else return f" .. math.max(i - 1, 1) .. " end\n"
    parts[#parts + 1] = "end\n"
end
parts[#parts + 1] = "return f60"
local source = table.concat(parts)
local total = 0
for round = 1, 1200 do
    local fn = assert(load(source .. " -- " .. round))
    total = total + #source
    if round % 100 == 0 then
        total = total + #tostring(fn()(2, 1))
    end
end
print(total)
