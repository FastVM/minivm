local function distance(a, b, row)
    local na, nb = #a, #b
    for j = 1, nb do
        row[j] = j
    end
    for i = 1, na do
        local ca = a[i]
        local diag, left = i - 1, i
        for j = 1, nb do
            local up = row[j]
            local cost = diag
            if ca ~= b[j] then
                if up < cost then
                    cost = up
                end
                if left < cost then
                    cost = left
                end
                cost = cost + 1
            end
            row[j] = cost
            diag = up
            left = cost
        end
    end
    return row[nb]
end

local x = 12345
local function rand(n)
    x = x * 16807 % 2147483647
    return x % n
end

local seqs = {}
for i = 1, 16 do
    local seq = {}
    for j = 1, 1400 + rand(200) do
        seq[j] = string.byte("ACGT", rand(4) + 1)
    end
    seqs[i] = seq
end
local row = {}
local total, least = 0, math.maxinteger
for i = 1, #seqs do
    for j = i + 1, #seqs do
        local d = distance(seqs[i], seqs[j], row)
        total = total + d
        if d < least then
            least = d
        end
    end
end
print(total, least)
