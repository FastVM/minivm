local acc = 0
local function show(...)
    local n = select("#", ...)
    acc = acc + n
    for i = 1, n do
        local v = select(i, ...)
        if math.type(v) == "integer" then
            acc = acc ~ v
        elseif type(v) == "string" then
            acc = acc + #v
        end
    end
end

local s = "abc"
for rep = 1, 2000000 do
    show(pcall(function()
        return rep % 7, s, rep * 0.5
    end))
    show(pcall(function()
        local t = {rep, rep + 1}
        return #t
    end))
end
print(acc)
