local function literals(out, o, src, from, to)
    while from <= to do
        local count = math.min(to - from + 1, 128)
        o = o + 1
        out[o] = count - 1
        for i = from, from + count - 1 do
            o = o + 1
            out[o] = src[i]
        end
        from = from + count
    end
    return o
end

local function compress(src, n, out, head)
    for i = 1, 65536 do
        head[i] = 0
    end
    local o, at, lit = 0, 1, 1
    while at + 3 <= n do
        local v = src[at] | src[at + 1] << 8 | src[at + 2] << 16 | src[at + 3] << 24
        local slot = (v * 16807 >> 15 & 0xffff) + 1
        local from = head[slot]
        head[slot] = at
        if from > 0 and at - from < 65536 and src[from] == src[at] and src[from + 1] == src[at + 1] and src[from + 2] == src[at + 2] and src[from + 3] == src[at + 3] then
            local len = 4
            while len < 131 and at + len <= n and src[from + len] == src[at + len] do
                len = len + 1
            end
            o = literals(out, o, src, lit, at - 1)
            local back = at - from
            out[o + 1] = len + 124
            out[o + 2] = back & 0xff
            out[o + 3] = back >> 8
            o = o + 3
            at = at + len
            lit = at
        else
            at = at + 1
        end
    end
    return literals(out, o, src, lit, n)
end

local function expand(src, n, out)
    local o, at = 0, 1
    while at <= n do
        local c = src[at]
        if c < 128 then
            for i = at + 1, at + c + 1 do
                o = o + 1
                out[o] = src[i]
            end
            at = at + c + 2
        else
            local from = o - (src[at + 1] | src[at + 2] << 8)
            for i = from + 1, from + c - 124 do
                o = o + 1
                out[o] = out[i]
            end
            at = at + 3
        end
    end
    return o
end

local x = 12345
local function rand(n)
    x = x * 16807 % 2147483647
    return x % n
end

local words = {}
for i = 1, 512 do
    local word = {}
    for j = 1, 2 + rand(8) do
        word[j] = 97 + rand(26)
    end
    word[#word + 1] = 32
    words[i] = word
end
local text, n = {}, 0
while n < 1000000 do
    local word = words[rand(512) * rand(512) // 512 + 1]
    for i = 1, #word do
        n = n + 1
        text[n] = word[i]
    end
end

local packed, back, head = {}, {}, {}
local size, sum = 0, 0
for round = 1, 40 do
    text[round * 7919] = 65 + round
    local len = compress(text, n, packed, head)
    size = size + len
    for i = 1, expand(packed, len, back) do
        sum = (sum * 31 + back[i]) & 0xffffffff
    end
end
print(n, size, sum)
