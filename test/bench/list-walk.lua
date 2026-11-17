local function build(seed, len)
    local head = nil
    for j = 0, len - 1 do
        head = {seed + j, head}
    end
    return head
end

local function walk(node)
    local s = 0
    while node do
        s = s + node[1]
        node = node[2]
    end
    return s
end

local window = {}
local checksum = 0
for i = 0, 29999 do
    local slot = i % 8 + 1
    window[slot] = build(i, 1000)
    checksum = checksum + walk(window[slot])
end
print(checksum)
