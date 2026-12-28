local abs = math.abs

local function sobel(src, dst, w, h, limit)
    local edges = 0
    for y = 1, h - 2 do
        local row = y * w
        for at = row + 2, row + w - 1 do
            local nw, n, ne = src[at - w - 1], src[at - w], src[at - w + 1]
            local sw, s, se = src[at + w - 1], src[at + w], src[at + w + 1]
            local gx = ne + 2 * src[at + 1] + se - nw - 2 * src[at - 1] - sw
            local gy = sw + 2 * s + se - nw - 2 * n - ne
            local mag = abs(gx) + abs(gy)
            if mag > 255 then
                mag = 255
            end
            if mag > limit then
                edges = edges + 1
            end
            dst[at] = mag
        end
    end
    return edges
end

local w, h = 1024, 1024
local src, dst = {}, {}
local x = 12345
for i = 1, w * h do
    local px, py = (i - 1) % w, (i - 1) // w
    x = x * 16807 % 2147483647
    src[i] = ((px ~ py) // 4 + x % 32) & 0xff
    dst[i] = 0
end
local edges = 0
for round = 1, 80 do
    edges = edges + sobel(src, dst, w, h, round * 3)
    src[round * 7919] = dst[round * 7907]
end
local sum = 0
for i = 1, w * h do
    sum = sum + dst[i]
end
print(edges, sum)
