local k, init = {}, {}
local p = 2
while #k < 64 do
    local is_prime = true
    for d = 2, p - 1 do
        if p % d == 0 then
            is_prime = false
            break
        end
    end
    if is_prime then
        k[#k + 1] = math.floor(p ^ (1 / 3) % 1 * 2 ^ 32)
        if #init < 8 then
            init[#init + 1] = math.floor(math.sqrt(p) % 1 * 2 ^ 32)
        end
    end
    p = p + 1
end

local w = {}

local function sha256(msg)
    local len = #msg
    msg = msg .. "\x80" .. string.rep("\0", -(len + 9) % 64) .. string.pack(">I8", len * 8)
    local h1, h2, h3, h4, h5, h6, h7, h8 = table.unpack(init)
    for at = 1, #msg, 64 do
        w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16] = string.unpack(">I4I4I4I4I4I4I4I4I4I4I4I4I4I4I4I4", msg, at)
        for i = 17, 64 do
            local x, y = w[i - 15], w[i - 2]
            local s0 = (x >> 7 | x << 25) ~ (x >> 18 | x << 14) ~ (x >> 3)
            local s1 = (y >> 17 | y << 15) ~ (y >> 19 | y << 13) ~ (y >> 10)
            w[i] = (w[i - 16] + s0 + w[i - 7] + s1) & 0xffffffff
        end
        local a, b, c, d, e, f, g, h = h1, h2, h3, h4, h5, h6, h7, h8
        for i = 1, 64 do
            local s1 = (e >> 6 | e << 26) ~ (e >> 11 | e << 21) ~ (e >> 25 | e << 7)
            local t1 = h + s1 + ((e & f) ~ (~e & g)) + k[i] + w[i]
            local s0 = (a >> 2 | a << 30) ~ (a >> 13 | a << 19) ~ (a >> 22 | a << 10)
            local t2 = s0 + ((a & b) ~ (a & c) ~ (b & c))
            h = g
            g = f
            f = e
            e = (d + t1) & 0xffffffff
            d = c
            c = b
            b = a
            a = (t1 + t2) & 0xffffffff
        end
        h1 = (h1 + a) & 0xffffffff
        h2 = (h2 + b) & 0xffffffff
        h3 = (h3 + c) & 0xffffffff
        h4 = (h4 + d) & 0xffffffff
        h5 = (h5 + e) & 0xffffffff
        h6 = (h6 + f) & 0xffffffff
        h7 = (h7 + g) & 0xffffffff
        h8 = (h8 + h) & 0xffffffff
    end
    return string.format("%08x%08x%08x%08x%08x%08x%08x%08x", h1, h2, h3, h4, h5, h6, h7, h8)
end

local bytes = {}
local x = 12345
for i = 1, 1000000 do
    x = x * 16807 % 2147483647
    bytes[i] = string.char(x & 0xff)
end
local body = table.concat(bytes)
print(sha256("abc"))
local digest = string.rep("0", 64)
for _ = 1, 60 do
    digest = sha256(digest .. body)
end
print(digest)
