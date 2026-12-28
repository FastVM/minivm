local function push(heap, size, item)
    local at = size
    while at > 1 do
        local up = at // 2
        local above = heap[up]
        if above <= item then
            break
        end
        heap[at] = above
        at = up
    end
    heap[at] = item
end

local function sink(heap, size, item)
    local at = 1
    while true do
        local child = at * 2
        if child > size then
            break
        end
        local below = heap[child]
        if child < size and heap[child + 1] < below then
            child = child + 1
            below = heap[child]
        end
        if item <= below then
            break
        end
        heap[at] = below
        at = child
    end
    heap[at] = item
end

local function dijkstra(first, to, cost, dist, heap, n, source)
    for i = 1, n do
        dist[i] = math.maxinteger
    end
    dist[source] = 0
    heap[1] = source
    local size = 1
    while size > 0 do
        local item = heap[1]
        size = size - 1
        if size > 0 then
            sink(heap, size, heap[size + 1])
        end
        local node, d = item & 0xffffffff, item >> 32
        if d == dist[node] then
            for e = first[node], first[node + 1] - 1 do
                local next, far = to[e], d + cost[e]
                if far < dist[next] then
                    dist[next] = far
                    size = size + 1
                    push(heap, size, far << 32 | next)
                end
            end
        end
    end
end

local x = 12345
local function rand(n)
    x = x * 16807 % 2147483647
    return x % n
end

local n = 40000
local first, to, cost, m = {}, {}, {}, 0
for i = 1, n do
    first[i] = m + 1
    m = m + 1
    to[m] = i % n + 1
    cost[m] = 1 + rand(1000)
    for _ = 1, 1 + rand(6) do
        m = m + 1
        to[m] = 1 + rand(n)
        cost[m] = 1 + rand(1000)
    end
end
first[n + 1] = m + 1

local dist, heap = {}, {}
local total, furthest = 0, 0
for _ = 1, 60 do
    dijkstra(first, to, cost, dist, heap, n, 1 + rand(n))
    for i = 1, n do
        total = total + dist[i]
        if dist[i] > furthest then
            furthest = dist[i]
        end
    end
end
print(m, total, furthest)
