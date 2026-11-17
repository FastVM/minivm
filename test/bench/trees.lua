local function bottom_up(item, depth)
    if depth > 0 then
        local i = item + item
        depth = depth - 1
        return {item, bottom_up(i - 1, depth), bottom_up(i, depth)}
    end
    return {item}
end

local function check(tree)
    if tree[2] then
        return tree[1] + check(tree[2]) - check(tree[3])
    end
    return tree[1]
end

local mindepth = 4
local maxdepth = 16
print("stretch", check(bottom_up(0, maxdepth + 1)))
local longlived = bottom_up(0, maxdepth)
for depth = mindepth, maxdepth, 2 do
    local iterations = 2 ^ (maxdepth - depth + mindepth)
    local sum = 0
    for _ = 1, iterations do
        sum = sum + check(bottom_up(1, depth)) + check(bottom_up(-1, depth))
    end
    print(depth, sum)
end
print("longlived", check(longlived))
