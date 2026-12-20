local text = string.rep("the quick brown fox jumps over the lazy dog ", 8)
local n = #text
local total = 0
for i = 1, 2400000 do
    local at = i % (n - 8) + 1
    local piece = text:sub(at, at + 7)
    total = total + piece:byte(1) + #piece:upper() + text:byte(at + 3)
    if piece:find("o", 1, true) then
        total = total + 1
    end
    local made = string.char(65 + i % 26, 97 + i % 26) .. piece
    if made < piece then
        total = total + 2
    end
    if i % 8 == 0 then
        total = total + #string.format("%d:%s:%5.2f", i, piece, i / 3)
        total = total + #piece:rep(3, "-") + #piece:reverse() + #piece:lower()
    end
end
print(total)
