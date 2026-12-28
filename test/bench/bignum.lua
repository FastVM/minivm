local BASE <const> = 1000000000

local function mul(a, b)
    local na, nb = #a, #b
    local r = {}
    for i = 1, na + nb do
        r[i] = 0
    end
    for i = 1, na do
        local ai, carry = a[i], 0
        for j = 1, nb do
            local k = i + j - 1
            local acc = ai * b[j] + r[k] + carry
            carry = acc // BASE
            r[k] = acc % BASE
        end
        r[i + nb] = carry
    end
    if r[na + nb] == 0 then
        r[na + nb] = nil
    end
    return r
end

local n = { 3 }
for _ = 1, 19 do
    n = mul(n, n)
end
local digits = 0
for i = 1, #n do
    local limb = n[i]
    while limb > 0 do
        digits = digits + limb % 10
        limb = limb // 10
    end
end
print(#n, digits, n[#n], n[1])
