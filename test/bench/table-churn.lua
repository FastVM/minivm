local t = {}
for i = 1, 12000000 do
    local k = "k" .. i
    t[k] = i
    t[k] = nil
end
print(next(t) == nil)
