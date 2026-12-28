local x = 12345
local function rand()
    x = x * 16807 % 2147483647
    return x / 2147483647.0
end

local function select_nth(points, lo, hi, nth, axis)
    while lo < hi do
        local pivot = points[(lo + hi) // 2][axis]
        local i, j = lo, hi
        while i <= j do
            while points[i][axis] < pivot do
                i = i + 1
            end
            while points[j][axis] > pivot do
                j = j - 1
            end
            if i <= j then
                points[i], points[j] = points[j], points[i]
                i = i + 1
                j = j - 1
            end
        end
        if nth <= j then
            hi = j
        elseif nth >= i then
            lo = i
        else
            break
        end
    end
end

local function build(points, lo, hi, depth)
    if lo > hi then
        return nil
    end
    local axis = depth % 3 + 1
    local mid = (lo + hi) // 2
    select_nth(points, lo, hi, mid, axis)
    return {
        point = points[mid],
        axis = axis,
        left = build(points, lo, mid - 1, depth + 1),
        right = build(points, mid + 1, hi, depth + 1),
    }
end

local function search(node, target, best)
    local point = node.point
    local dx, dy, dz = point[1] - target[1], point[2] - target[2], point[3] - target[3]
    local distance = dx * dx + dy * dy + dz * dz
    best.visits = best.visits + 1
    if distance < best.distance then
        best.distance = distance
        best.point = point
    end
    local gap = target[node.axis] - point[node.axis]
    local near, far = node.left, node.right
    if gap > 0.0 then
        near, far = far, near
    end
    if near then
        search(near, target, best)
    end
    if far and gap * gap < best.distance then
        search(far, target, best)
    end
end

local points = {}
for i = 1, 50000 do
    points[i] = {rand(), rand(), rand()}
end
local root = build(points, 1, #points, 0)
local total, visits, sum = 0.0, 0, 0.0
for _ = 1, 100000 do
    local best = {distance = math.huge, visits = 0}
    search(root, {rand(), rand(), rand()}, best)
    total = total + math.sqrt(best.distance)
    visits = visits + best.visits
    sum = sum + best.point[1]
end
print(string.format("%.6f %d %.6f", total, visits, sum))
