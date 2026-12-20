local lines = {}
for i = 1, 200 do
    lines[i] = "user" .. i .. "@host" .. i % 17 .. ".example.org  key=" .. i * 31 .. "; flag=" .. (i % 2 == 0 and "on" or "off")
end
local total = 0
for _ = 1, 1200 do
    for i = 1, #lines do
        local line = lines[i]
        local user, host = line:match("^(%w+)@([%w%.]+)")
        total = total + #user + #host
        local key = line:match("key=(%d+)")
        total = total + tonumber(key)
        for word in line:gmatch("%a+") do
            total = total + #word
        end
        local swapped, hits = line:gsub("(%w+)=(%w+)", "%2=%1")
        total = total + #swapped + hits
        if line:find("flag=on", 1, true) then
            total = total + 1
        end
        total = total + #line:gsub("%s+", " ")
    end
end
print(total)
