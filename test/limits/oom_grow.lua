local keep = {}
local ok, err = pcall(function()
    local n = 0
    while true do
        n = n + 1
        keep[n] = n
    end
end)
print(ok, err)
keep = nil
collectgarbage()
local t = {}
for i = 1, 1000 do
    t[i] = { i }
end
print("alive", #t)
