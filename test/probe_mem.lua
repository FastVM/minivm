local f = assert(io.open("/proc/self/smaps", "r"))
local name = "?"
local total = 0
for line in f:lines() do
    local range, rest = line:match("^(%x+%-%x+) %S+ %S+ %S+ %S+%s*(.*)$")
    if range then
        name = rest ~= "" and rest or "[anon]"
    else
        local kb = line:match("^Rss:%s+(%d+) kB")
        if kb and tonumber(kb) > 0 then
            total = total + tonumber(kb)
            io.write(tostring(tonumber(kb)), " kB  ", name, "\n")
        end
    end
end
f:close()
io.write(tostring(total), " kB  total\n")
