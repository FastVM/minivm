local N = tonumber(arg[2]) or 200000

local function sift_up(heap, at, v)
    while at > 1 and v < heap[at // 2] do
        heap[at] = heap[at // 2]
        at = at // 2
    end
    heap[at] = v
end

local function sift_down(heap, size, last)
    local at = 1
    while at * 2 <= size do
        local child = at * 2
        if child < size and heap[child + 1] < heap[child] then
            child = child + 1
        end
        if heap[child] >= last then
            break
        end
        heap[at] = heap[child]
        at = child
    end
    heap[at] = last
end

local function run(pop)
    local heap, size, x, sum = {}, 0, 12345, 0
    for i = 1, N do
        x = x * 16807 % 2147483647
        size = size + 1
        sift_up(heap, size, x)
        if i % 3 == 0 then
            local last = pop(heap, size)
            size = size - 1
            sum = sum + heap[1] % 7
            sift_down(heap, size, last)
        end
    end
    while size > 1 do
        local last = pop(heap, size)
        size = size - 1
        sum = sum + heap[1] % 7
        sift_down(heap, size, last)
    end
    return sum
end

local function heap_nil()
    return run(function(heap, size)
        local last = heap[size]
        heap[size] = nil
        return last
    end)
end

local function heap_keep()
    return run(function(heap, size)
        return heap[size]
    end)
end

local function heap_remove()
    return run(function(heap)
        return table.remove(heap)
    end)
end

local function stack()
    local t, sum = {}, 0
    for i = 1, N * 10 do
        t[#t + 1] = i
        if i % 4 ~= 0 then
            sum = sum + t[#t]
            t[#t] = nil
        end
    end
    return sum
end

local probes = {
    {"heap_nil", heap_nil},
    {"heap_keep", heap_keep},
    {"heap_remove", heap_remove},
    {"stack", stack},
}
for _, p in ipairs(probes) do
    if arg[1] == nil or arg[1] == p[1] then
        local best = math.huge
        local first
        local s
        for _ = 1, 9 do
            local t0 = os.clock()
            s = p[2]()
            local took = os.clock() - t0
            first = first or took
            best = math.min(best, took)
        end
        print(string.format("%-12s first %.4f best %.4f  %.6g", p[1], first, best, s))
    end
end
