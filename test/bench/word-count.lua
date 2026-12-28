local x = 12345
local function rand(n)
    x = x * 16807 % 2147483647
    return x % n
end

local vocab = {}
for i = 1, 4000 do
    local letters = {}
    for j = 1, 2 + rand(8) do
        letters[j] = string.char(97 + rand(26))
    end
    vocab[i] = table.concat(letters)
end

local marks = {" ", " ", " ", " ", ", ", ". ", "\n", " - "}
local parts = {}
for i = 1, 200000 do
    local word = vocab[rand(4000) * rand(4000) // 4000 + 1]
    if rand(8) == 0 then
        word = word:sub(1, 1):upper() .. word:sub(2)
    end
    parts[#parts + 1] = word
    parts[#parts + 1] = marks[rand(8) + 1]
end
local text = table.concat(parts)

local function count(text)
    local counts, order = {}, {}
    for found in text:gmatch("%a+") do
        local word = found:lower()
        local n = counts[word]
        if n then
            counts[word] = n + 1
        else
            counts[word] = 1
            order[#order + 1] = word
        end
    end
    table.sort(order, function(a, b)
        local m, n = counts[a], counts[b]
        if m ~= n then
            return m > n
        else
            return a < b
        end
    end)
    return counts, order
end

local sum = 0
for round = 1, 8 do
    local counts, order = count(text)
    for i = 1, #order do
        sum = (sum * 31 + counts[order[i]] * #order[i]) & 0xffffffff
    end
    if round == 8 then
        print(#text, #order, order[1], counts[order[1]], order[#order], sum)
    end
end
