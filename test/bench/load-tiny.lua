local total = 0
for i = 1, 200000 do
    total = total + load("return " .. i .. " + 1")()
end
local fns = {}
for i = 1, 20000 do
    fns[i % 100 + 1] = load("local a, b = ... return a * " .. i .. " + b")
    total = total + fns[i % 100 + 1](i, 2)
end
print(total)
