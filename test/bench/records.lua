local points = {}
for i = 1, 400000 do
    points[i] = {x = i, y = i + 1, z = i + 2}
end
local pairs_of = {}
for i = 1, 400000 do
    pairs_of[i] = {name = i, next = points[i]}
end
local s = 0
for _ = 1, 20 do
    for i = 1, #points do
        local p = points[i]
        s = s + p.x + p.y - p.z + pairs_of[i].next.x
    end
end
print(s)
