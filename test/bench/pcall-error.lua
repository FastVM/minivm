local function risky(i)
    if i % 7 == 0 then
        error("bad " .. i % 3)
    elseif i % 11 == 0 then
        error({code = i})
    end
    return i * 2
end

local ok_count, err_count, sum = 0, 0, 0
for i = 1, 9000000 do
    local ok, v = pcall(risky, i)
    if ok then
        ok_count = ok_count + 1
        sum = sum + v
    else
        err_count = err_count + 1
    end
end
local handled = 0
for i = 1, 900000 do
    local ok, v = xpcall(risky, function(e) return type(e) end, i)
    if not ok and v == "table" then
        handled = handled + 1
    end
end
print(ok_count, err_count, sum, handled)
