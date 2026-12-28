local QUOTE <const> = 34
local COMMA <const> = 44
local MINUS <const> = 45
local DOT <const> = 46
local ZERO <const> = 48
local NINE <const> = 57
local COLON <const> = 58
local OPEN_LIST <const> = 91
local BACKSLASH <const> = 92
local CLOSE_LIST <const> = 93
local LOWER_A <const> = 97
local LOWER_T <const> = 116
local LOWER_Z <const> = 122
local OPEN_MAP <const> = 123
local CLOSE_MAP <const> = 125

local byte = string.byte

local function scan(text, hash)
    local at, n = 1, #text
    local depth, deepest, marks, strings, trues, sum, places = 0, 0, 0, 0, 0, 0, 0
    while at <= n do
        local c = byte(text, at)
        at = at + 1
        if c == QUOTE then
            strings = strings + 1
            c = byte(text, at)
            while c ~= QUOTE do
                if c == BACKSLASH then
                    at = at + 1
                    c = byte(text, at)
                end
                hash = (hash * 31 + c) & 0xffffffff
                at = at + 1
                c = byte(text, at)
            end
            at = at + 1
        elseif c == COMMA or c == COLON then
            marks = marks + 1
        elseif c == MINUS or c >= ZERO and c <= NINE then
            local is_neg = c == MINUS
            local value = 0
            if not is_neg then
                value = c - ZERO
            end
            c = byte(text, at)
            while c >= ZERO and c <= NINE do
                value = value * 10 + c - ZERO
                at = at + 1
                c = byte(text, at)
            end
            if c == DOT then
                at = at + 1
                c = byte(text, at)
                while c >= ZERO and c <= NINE do
                    value = value * 10 + c - ZERO
                    places = places + 1
                    at = at + 1
                    c = byte(text, at)
                end
            end
            if is_neg then
                value = -value
            end
            sum = sum + value
        elseif c == OPEN_MAP or c == OPEN_LIST then
            depth = depth + 1
            if depth > deepest then
                deepest = depth
            end
        elseif c == CLOSE_MAP or c == CLOSE_LIST then
            depth = depth - 1
        elseif c >= LOWER_A and c <= LOWER_Z then
            if c == LOWER_T then
                trues = trues + 1
            end
            c = byte(text, at)
            while c >= LOWER_A and c <= LOWER_Z do
                at = at + 1
                c = byte(text, at)
            end
        end
    end
    return hash, deepest, marks, strings, trues, sum, places
end

local x = 12345
local function rand(n)
    x = x * 16807 % 2147483647
    return x % n
end

local rows = {}
for i = 1, 10000 do
    local flag = "false"
    if rand(2) == 1 then
        flag = "true"
    end
    rows[i] = string.format('{"id": %d, "name": "user \\"%x\\"", "tags": ["%x", "%x"], "score": %d.%02d, "delta": -%d, "ok": %s, "ref": null}', i, rand(1000000), rand(65536), rand(65536), rand(1000), rand(100), rand(1000), flag)
end
local text = "[" .. table.concat(rows, ",\n") .. "]\n"

local hash, total = 0, 0
for _ = 1, 150 do
    local deepest, marks, strings, trues, sum, places
    hash, deepest, marks, strings, trues, sum, places = scan(text, hash)
    total = total + deepest + marks + strings + trues + sum + places
end
print(#text, hash, total)
