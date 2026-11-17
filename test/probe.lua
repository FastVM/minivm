local N = tonumber(arg[2]) or 2000
local R = 10

local function A(i, j)
    local ij = i + j - 1
    return 1.0 / (ij * (ij - 1) * 0.5 + i)
end

local x = {}
for i = 1, N do
    x[i] = 1.0 + i * 0.001
end

local function full(x)
    local s = 0
    for _ = 1, R do
        for i = 1, N do
            local a = 0
            for j = 1, N do
                a = a + x[j] * A(j, i)
            end
            s = s + a
        end
    end
    return s
end

local function av(x)
    local s = 0
    for _ = 1, R do
        for i = 1, N do
            local a = 0
            for j = 1, N do
                a = a + x[j] * A(i, j)
            end
            s = s + a
        end
    end
    return s
end

local function avn_body(x, y, n)
    for i = 1, n do
        local a = 0
        for j = 1, n do
            a = a + x[j] * A(i, j)
        end
        y[i] = a
    end
end

local function avn(x)
    local y = {}
    for _ = 1, R do
        avn_body(x, y, N)
    end
    return y[1]
end

local function fulln_body(x, n)
    local s = 0
    for i = 1, n do
        local a = 0
        for j = 1, n do
            a = a + x[j] * A(j, i)
        end
        s = s + a
    end
    return s
end

local function fulln(x)
    local s = 0
    for _ = 1, R do
        s = s + fulln_body(x, N)
    end
    return s
end

local function inline(x)
    local s = 0
    for _ = 1, R do
        for i = 1, N do
            local a = 0
            for j = 1, N do
                local ij = j + i - 1
                a = a + x[j] * (1.0 / (ij * (ij - 1) * 0.5 + j))
            end
            s = s + a
        end
    end
    return s
end

local function inl_k(x)
    local s = 0
    for _ = 1, R do
        for i = 1, N do
            local a = 0
            for j = 1, N do
                local ij = j + i - 1
                a = a + x[j] * (1.0 / (ij * (ij - 1) * 0.5 + 1.5))
            end
            s = s + a
        end
    end
    return s
end

local function inl_d(x)
    local s = 0
    for _ = 1, R do
        for i = 1, N do
            local a = 0
            for j = 1, N do
                local ij = j + i - 1
                a = a + (ij * (ij - 1) * 0.5 + j) / x[j]
            end
            s = s + a
        end
    end
    return s
end

local function inl_m(x)
    local s = 0
    for _ = 1, R do
        for i = 1, N do
            local a = 0
            for j = 1, N do
                local ij = j + i - 1
                a = a + x[j] * (1.0 * (ij * (ij - 1) * 0.5 + j))
            end
            s = s + a
        end
    end
    return s
end

local function noload()
    local s = 0
    for _ = 1, R do
        for i = 1, N do
            local a = 0
            for j = 1, N do
                local ij = j + i - 1
                a = a + (1.0 / (ij * (ij - 1) * 0.5 + j))
            end
            s = s + a
        end
    end
    return s
end

local function noload_br()
    local s = 0
    for _ = 1, R do
        for i = 1, N do
            local a = 0
            for j = 1, N do
                local ij = j + i - 1
                if ij < 0 then
                    a = a + 1.0
                end
                a = a + (1.0 / (ij * (ij - 1) * 0.5 + j))
            end
            s = s + a
        end
    end
    return s
end

local function nodiv()
    local s = 0
    for _ = 1, R do
        for i = 1, N do
            local a = 0
            for j = 1, N do
                local ij = j + i - 1
                a = a + x[j] * (ij * (ij - 1) * 0.5 + j)
            end
            s = s + a
        end
    end
    return s
end

local function intonly()
    local s = 0
    for _ = 1, R do
        for i = 1, N do
            local a = 0
            for j = 1, N do
                local ij = j + i - 1
                a = a + ij * (ij - 1)
            end
            s = s + a
        end
    end
    return s
end

local function Av(x, y, n)
    for i = 1, n do
        local a = 0
        for j = 1, n do
            a = a + x[j] * A(i, j)
        end
        y[i] = a
    end
end

local function Atv(x, y, n)
    for i = 1, n do
        local a = 0
        for j = 1, n do
            a = a + x[j] * A(j, i)
        end
        y[i] = a
    end
end

local function spectral(one)
    local u, v, t = {}, {}, {}
    for i = 1, N do
        u[i] = one
    end
    for _ = 1, 10 do
        Av(u, t, N)
        Atv(t, v, N)
        Av(v, t, N)
        Atv(t, u, N)
    end
    return u[1] + v[1]
end

local function spec()
    return spectral(1)
end

local function avonly()
    local u, t = {}, {}
    for i = 1, N do
        u[i] = 1.0
    end
    for _ = 1, 20 do
        Av(u, t, N)
        Av(t, u, N)
    end
    return u[1]
end

local function atvfull()
    local u, t = {}, {}
    for i = 1, N do
        u[i] = 1.0
        t[i] = 1.0
    end
    for _ = 1, 20 do
        Atv(u, t, N)
        Atv(t, u, N)
    end
    return u[1]
end

local function atvonly()
    local u, t = {}, {}
    for i = 1, N do
        u[i] = 1.0
    end
    for _ = 1, 20 do
        Atv(u, t, N)
        Atv(t, u, N)
    end
    return u[1]
end

local function specf()
    return spectral(1.0)
end

local probes = {
    {"spec", spec},
    {"avonly", avonly},
    {"atvonly", atvonly},
    {"atvfull", atvfull},
    {"specf", specf},
    {"full", full},
    {"av", av},
    {"fulln", fulln},
    {"avn", avn},
    {"inline", inline},
    {"inl_k", inl_k},
    {"inl_d", inl_d},
    {"inl_m", inl_m},
    {"noload", noload},
    {"noload_br", noload_br},
    {"nodiv", nodiv},
    {"intonly", intonly},
}
for _, p in ipairs(probes) do
    if arg[1] == nil or arg[1] == p[1] then
        local best = math.huge
        local first
        local s
        for _ = 1, 5 do
            local t0 = os.clock()
            s = p[2](x)
            local took = os.clock() - t0
            first = first or took
            best = math.min(best, took)
        end
        print(string.format("%-8s first %.3f best %.3f  %.6g", p[1], first, best, s))
    end
end
