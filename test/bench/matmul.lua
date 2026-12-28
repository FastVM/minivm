local x = 12345
local function matrix(n)
    local m = {}
    for i = 1, n do
        local row = {}
        for j = 1, n do
            x = x * 16807 % 2147483647
            row[j] = x / 2147483647
        end
        m[i] = row
    end
    return m
end

local function mul(a, b, n)
    local c = {}
    for i = 1, n do
        local ai, ci = a[i], {}
        for j = 1, n do
            ci[j] = 0.0
        end
        for k = 1, n do
            local aik, bk = ai[k], b[k]
            for j = 1, n do
                ci[j] = ci[j] + aik * bk[j]
            end
        end
        c[i] = ci
    end
    return c
end

local n = 720
local a = matrix(n)
local b = matrix(n)
local c = mul(a, b, n)
local trace, sum = 0.0, 0.0
for i = 1, n do
    local ci = c[i]
    trace = trace + ci[i]
    for j = 1, n do
        sum = sum + ci[j]
    end
end
print(string.format("%.3f %.3f", trace, sum))
