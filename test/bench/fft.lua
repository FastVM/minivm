local function fft(re, im, n, cos, sin)
    local j = 0
    for i = 0, n - 2 do
        if i < j then
            re[i + 1], re[j + 1] = re[j + 1], re[i + 1]
            im[i + 1], im[j + 1] = im[j + 1], im[i + 1]
        end
        local bit = n >> 1
        while j & bit ~= 0 do
            j = j ~ bit
            bit = bit >> 1
        end
        j = j | bit
    end
    local half = 1
    while half < n do
        local step = n // (half * 2)
        for start = 1, n, half * 2 do
            local k = 1
            for a = start, start + half - 1 do
                local b = a + half
                local wr, wi = cos[k], sin[k]
                local br, bi = re[b], im[b]
                local tr = br * wr - bi * wi
                local ti = br * wi + bi * wr
                local ar, ai = re[a], im[a]
                re[a] = ar + tr
                im[a] = ai + ti
                re[b] = ar - tr
                im[b] = ai - ti
                k = k + step
            end
        end
        half = half * 2
    end
end

local n = 32768
local cos, sin, nis = {}, {}, {}
for i = 1, n // 2 do
    local angle = 2.0 * math.pi * (i - 1) / n
    cos[i] = math.cos(angle)
    sin[i] = -math.sin(angle)
    nis[i] = math.sin(angle)
end
local re, im = {}, {}
local x = 12345
for i = 1, n do
    x = x * 16807 % 2147483647
    re[i] = x / 2147483647 - 0.5
    im[i] = 0.0
end
local total = 0.0
for round = 1, 150 do
    fft(re, im, n, cos, sin)
    total = total + re[round + 1] * re[round + 1] + im[round + 1] * im[round + 1]
    local scale = 1.0 / n
    for i = 1, n do
        re[i] = re[i] * scale
        im[i] = im[i] * scale
    end
    fft(re, im, n, cos, nis)
    total = total + re[round]
end
print(string.format("%.6f %.6f", total, re[n]))
