local keep = nil
local ok, err = pcall(function()
    while true do
        keep = { keep }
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
