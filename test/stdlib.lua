assert(string.len("abc") == 3 and ("abc"):upper() == "ABC" and ("ABC"):lower() == "abc")

do
    local seed, sum = 7, 0
    local function note(x)
        sum = (sum * 31 + x) % 1000000007
    end
    local function sorted(n, keys, mode)
        local t = {}
        for i = 1, n do
            seed = (seed * 1103515245 + 12345) % 2147483648
            t[i] = {k = seed // 65536 % keys, id = i}
        end
        local s, cmp = t, function(a, b)
            note(a.id * 1000 + b.id)
            return a.k < b.k
        end
        if mode == "meta" then
            local mt = {__lt = cmp}
            for i = 1, n do
                setmetatable(t[i], mt)
            end
            cmp = nil
        elseif mode == "proxy" then
            s = setmetatable({}, {
                __len = function() return n end,
                __index = function(_, i) note(i) return t[i] end,
                __newindex = function(_, i, v) note(-i) t[i] = v end,
            })
        elseif mode == "hook" then
            debug.sethook(function() end, "l")
        end
        table.sort(s, cmp)
        debug.sethook()
        for i = 1, n do
            note(t[i].id)
        end
    end
    for _, mode in ipairs({"plain", "meta", "proxy", "hook"}) do
        for _, n in ipairs({2, 3, 4, 5, 10, 99, 100, 101, 500}) do
            sorted(n, 5, mode)
            sorted(n, 1000, mode)
        end
    end
    assert(sum == 961273232)
    local t = {3, 1, "a", 2, 5}
    assert(not pcall(table.sort, t) and table.concat(t, " ") == "3 1 a 2 5")
    t = {1, 2.0, 1.0, 2, 3, 3.0, 1, 1.0, 2.0, 2}
    table.sort(t)
    assert(table.concat(t, " ") == "1 1 1.0 1.0 2.0 2 2 2.0 3.0 3")
    assert(select(2, pcall(assert)) == "bad argument #1 to 'assert' (value expected)")
end
do
    local file = assert(io.tmpfile())
    local long, want = ("x"):rep(700), {}
    for i = 1, 400 do
        assert(file:write("a", i, "", -i, "bc", i % 50 == 0 and long or "-", "\n") == file)
        want[#want + 1] = "a" .. i .. -i .. "bc" .. (i % 50 == 0 and long or "-") .. "\n"
    end
    assert(file:write() == file and file:write(0.5, math.mininteger, ("p"):rep(300), ("q"):rep(300)) == file)
    want[#want + 1] = "0.5" .. math.mininteger .. ("p"):rep(300) .. ("q"):rep(300)
    local ok, msg = pcall(file.write, file, "kept", {})
    assert(not ok and msg:find("string expected, got table", 1, true), msg)
    want[#want + 1] = "kept"
    file:seek("set")
    assert(file:read("a") == table.concat(want))
    local out = io.output()
    io.output(file)
    assert(io.write("one", 2) == file)
    assert(io.output() == file)
    file:seek("end", -4)
    assert(file:read("a") == "one2")
    file:close()
    assert(not pcall(file.write, file, "x") and not pcall(io.write, "x"))
    io.output(out)
    assert(not pcall(file.write) and not pcall(file.write, "x", "y") and not pcall(file.write, {}, "y"))
    assert(not pcall(function() return file.missing.field end) and file.missing == nil)
end
assert(("abc"):sub(2) == "bc" and ("abc"):sub(-1) == "c" and ("abc"):sub(2, 1) == "")
assert(("ab"):rep(3) == "ababab" and ("ab"):rep(3, ",") == "ab,ab,ab")
assert(("abc"):reverse() == "cba" and ("abc"):byte(2) == 98 and string.char(72, 105) == "Hi")
assert(string.format("%d %s %5.2f %x %q", 42, "s", 3.14159, 255, "a\nb") == '42 s  3.14 ff "a\\\nb"')
assert(string.format("%5s|%-5s|", "ab", "cd") == "   ab|cd   |")
do
    local function left(s, w)
        return string.rep(" ", w - #s) .. s
    end
    for _, w in ipairs({1, 5, 12, 99}) do
        for _, v in ipairs({0, -7, 123456, math.mininteger, 1.5, -2.25, 1e300, 1 / 0}) do
            for _, conv in ipairs({"s", ".3f", "g", ".12g", "f"}) do
                local got, want = string.format("<%" .. w .. conv .. ">", v), string.format("%-" .. conv, v)
                assert(got == "<" .. left(want, w) .. ">", got)
            end
        end
        for _, s in ipairs({"", "ab", ("x"):rep(99), ("y"):rep(100), ("z"):rep(300)}) do
            assert(string.format("%" .. w .. "s", s) == left(s, w) and string.format("%" .. w .. "d", #s) == left(tostring(#s), w))
        end
    end
    assert(string.format("%05d|%05.1f|%+d|%5.3d", 42, 2.5, 3, 7) == "00042|002.5|+3|  007")
    assert(not pcall(string.format, "%5s", "a\0b") and not pcall(string.format, "%5%") and not pcall(string.format, "%100d", 1))
    for _, s in ipairs({"", "a", "abc", ("long"):rep(20)}) do
        for _, sep in ipairs({"", "-", ", ", ("sep"):rep(10)}) do
            for n = -1, 6 do
                local parts = {}
                for i = 1, n do
                    parts[i] = s
                end
                assert(s:rep(n, sep) == table.concat(parts, sep))
            end
        end
    end
    assert(("x"):rep(3, nil) == "xxx" and ("x"):rep(3, 0) == "x0x0x" and not pcall(string.rep, "x", 1 << 40, "y"))
end
local function slow_tostring(x)
    local s = string.format("%-.15g", x)
    if tonumber(s) ~= x then
        s = string.format("%-.17g", x)
    end
    if not s:find("[^%-%d]") then
        s = s .. ".0"
    end
    return s
end
local floats = {1e-4, 1.5e-4, 9.99e-5, 1e14 + 0.5, 123456789012345.6, 99999999999999.9, 999999999999999.0, 1e15, 0.1 + 0.2, 1 / 3, -0.0, 0.0, 2 ^ 53, 0.123456789012345, -2.5e-3, 1e300, 5e-324}
for i = -300, 300 do
    floats[#floats + 1] = i / 8
    floats[#floats + 1] = i / 10
    floats[#floats + 1] = i / 1000 + 0.0
    floats[#floats + 1] = i * 1.1
end
local fixed = {0.125, 0.375, 2.5, 3.5, -2.5, 2.675, 1.005, -0.001, -0.0, 1e-300, 4503599627370495.5, 2 ^ 52, 2 ^ 53, 1e18, 123456.789, 0.5, 1.5}
for i = -200, 200 do
    fixed[#fixed + 1] = i / 3
    fixed[#fixed + 1] = i / 7 * 1e-5
    fixed[#fixed + 1] = i * 1e6 / 9
end
for _, x in ipairs(fixed) do
    for p = 0, 10 do
        local want = string.format("%-." .. p .. "f", x)
        assert(string.format("%." .. p .. "f", x) == want, x .. " %." .. p .. "f")
        assert(string.format("%12." .. p .. "f", x) == string.rep(" ", 12 - #want) .. want)
    end
    assert(string.format("%f", x) == string.format("%-f", x))
end
do
    local general = {0, -0.0, 7, -7, 65536, 2 ^ 53, math.maxinteger, math.mininteger, 1 / 0, -1 / 0, 0 / 0, 5e-324, 1e300}
    for e = -7, 17 do
        for _, m in ipairs({1, 1.5, 3.14159265358979, 9.5, 9.995, 9.9999999, 9.99999999999995, 9.999999999999999, 1.0000000000000002, 2 / 3}) do
            general[#general + 1] = m * 10.0 ^ e
            general[#general + 1] = -m * 10.0 ^ e
        end
    end
    for i = 1, 3000 do
        general[#general + 1] = math.random() * 10.0 ^ math.random(-6, 16)
    end
    for _, x in ipairs(general) do
        for p = 0, 17 do
            local got, want = string.format("%." .. p .. "g", x), string.format("%-." .. p .. "g", x)
            assert(got == want, got .. " ~= " .. want .. " for %." .. p .. "g")
        end
        assert(string.format("<%g>", x) == "<" .. string.format("%-g", x) .. ">")
    end
    local rope = ("r"):rep(200) .. ("s"):rep(100)
    for i = 1, 200 do
        assert(string.format("%s=%d%%", "k", i) == "k=" .. i .. "%" and string.format("%s", -i) == tostring(-i))
        assert(string.format("%s%s", rope, i) == rope .. i and string.format("%s|", rope:sub(1, 254)) == rope:sub(1, 254) .. "|")
        assert(string.format("%s|", rope:sub(1, 255)) == rope:sub(1, 255) .. "|" and string.format("%s|", rope:sub(1, 256)) == rope:sub(1, 256) .. "|")
        assert(string.format("%d", 3.0) == "3" and string.format("%s %s", 1.5, nil) == "1.5 nil" and string.format("%d", "12") == "12")
        assert(string.format("a\0%s\0", "b\0c") == "a\0b\0c\0" and string.format("") == "" and string.format("%.3s", "abcd") == "abc")
        assert(not pcall(string.format, "%d", 1.5) and not pcall(string.format, "%d") and not pcall(string.format, "%y", 1) and not pcall(string.format, "%") and not pcall(string.format, "%.123g", 1))
    end
    assert(select(2, pcall(string.format, "%d", "x")) == "bad argument #2 to 'string.format' (number expected, got string)")
end
assert(("ab1"):match("%a+") == "ab" and os.setlocale("C") == "C" and ("ab1"):match("%a+") == "ab" and ("aB"):upper() == "AB")
for i = -100, 100000 do
    assert(tostring(i) == string.format("%1d", i))
end
assert(tostring(math.maxinteger) == string.format("%1d", math.maxinteger) and tostring(math.mininteger) == string.format("%1d", math.mininteger))
for _, x in ipairs(floats) do
    assert(tostring(x) == slow_tostring(x) and x .. "" == slow_tostring(x), tostring(x) .. " ~= " .. slow_tostring(x))
end

assert(("hello world"):find("o w") == 5)
assert(("hello"):find("l+") == 3)
assert(select(2, ("hello"):find("l+")) == 4)
assert(("key=val"):match("(%w+)=(%w+)") == "key")
assert(select(2, ("key=val"):match("(%w+)=(%w+)")) == "val")
local words = {}
for w in ("a bb ccc"):gmatch("%a+") do
    words[#words + 1] = w
end
assert(#words == 3 and words[3] == "ccc")
assert(("aaa"):gsub("a", "b") == "bbb")
assert(select(2, ("aaa"):gsub("a", "b", 2)) == 2)
assert(("hello"):gsub("l", {l = "L"}) == "heLLo")
assert(("abc"):gsub("%w", function(c) return c:upper() end) == "ABC")
assert(("x = 1"):gsub("%s*=%s*", "=") == "x=1")
assert(("aaa"):match("a+a") == "aaa" and ("abc"):match("[ab]+b?c") == "abc" and ("ab1"):match("%a*()%d") == 3)
assert(("ab"):match("%a+%d") == nil and ("ba"):match("a*$") == "a" and ("abab"):match("(a*)b$") == "a")
assert(("x=1;yy=22"):gsub("(%w+)=(%w+)", "%2=%1") == "1=x;22=yy")
assert(("aaac aab"):find("a+b") == 6 and ("xaab"):find("(a+)%1") == 2 and ("abc  de"):find("%a+$") == 6)
assert(select(2, pcall(string.gsub, "a)b", "(()%)", "<%1>")) == "unfinished capture" and ("a)b"):gsub("(()%)", "<%2>") == "a<2>b")

do
    local function same(a, b)
        assert(a.n == b.n)
        for i = 1, a.n do
            assert(a[i] == b[i])
        end
    end
    local text = "key = val, x1=22; (nested (parens)) abcdefghijklmnopqrstuvwxyz"
    local patterns = {"%w+", "^%w+", "^=", "(%w+)%s*=%s*(%w+)", "()%d()", "%b()", "%f[%w]%w+", "x", "", "$", "(.)%1", "[%(", "(a", "%", "zz+", "a)"}
    for n = 12, 18 do
        patterns[#patterns + 1] = ("(.)"):rep(n)
    end
    for _, p in ipairs(patterns) do
        for init = -5, #text + 3, 4 do
            for _, f in ipairs({string.find, string.match}) do
                same(table.pack(pcall(f, text, p, init)), table.pack(pcall(f, text, p, tostring(init))))
            end
        end
        same(table.pack(pcall(string.find, text, p)), table.pack(pcall(string.find, text, p, "1")))
        same(table.pack(pcall(string.match, text, p)), table.pack(pcall(string.match, text, p, "1")))
    end
    for i = -70, 70, 3 do
        for j = -70, 70 do
            same(table.pack(text:byte(i, j)), table.pack(text:byte(tostring(i), j)))
        end
    end
end

local packed = string.pack("<i4", 258)
assert(#packed == 4 and packed:byte(1) == 2 and packed:byte(2) == 1)
assert(string.unpack("<i4", packed) == 258)

local t = {5, 2, 8, 1}
table.sort(t)
assert(table.concat(t, ",") == "1,2,5,8")
table.sort(t, function(x, y) return x > y end)
assert(table.concat(t, ",") == "8,5,2,1")
local big = {}
for i = 1, 200 do
    big[i] = (i * 7919) % 1000
end
table.sort(big, function(x, y) return x > y end)
for i = 2, 200 do
    assert(big[i - 1] >= big[i])
end
assert(select(2, pcall(table.sort, {3, 1, 2, 5, 4}, function() return true end)) == "invalid order function for sorting")
assert(select(2, pcall(table.sort, {1, 2, 3}, function() error("cmp", 0) end)) == "cmp")
for n = 2, 12 do
    for stop = 1, 30 do
        local arr = {}
        for i = 1, n do
            arr[i] = i - 1
        end
        local calls = 0
        pcall(table.sort, arr, function(x, y)
            calls = calls + 1
            if calls == stop then
                error("stop", 0)
            end
            return x > y
        end)
        local seen = {}
        for i = 1, n do
            seen[arr[i]] = (seen[arr[i]] or 0) + 1
        end
        for v = 0, n - 1 do
            assert(seen[v] == 1, "sort interrupted by an error must leave a permutation")
        end
    end
end
local proxy = setmetatable({}, {__index = function(_, k) return ({5, 3, 9, 1})[k] end, __newindex = rawset, __len = function() return 4 end})
table.sort(proxy, function(x, y) return x < y end)
assert(rawget(proxy, 1) == 1 and rawget(proxy, 4) == 9)
local saved_error = error
error = nil
local sorted_ok, sorted_msg = pcall(table.sort, {3, 1, 2, 5, 4}, function() return true end)
error = saved_error
assert(not sorted_ok and sorted_msg == "invalid order function for sorting")
table.insert(t, 3)
table.insert(t, 1, 9)
assert(table.concat(t, ",") == "9,8,5,2,1,3")
assert(table.remove(t) == 3 and table.remove(t, 1) == 9)
assert(table.concat(t, ",") == "8,5,2,1")
assert(select("#", table.unpack({1, 2, 3})) == 3)
assert(select(2, pcall(table.concat, setmetatable({}, {__len = function() return 1.5 end}), {})) == "object length is not an integer")
local moved = table.move({1, 2, 3}, 1, 3, 2, {})
assert(moved[1] == nil and moved[2] == 1 and moved[4] == 3)

assert(math.floor(3.7) == 3 and math.ceil(3.2) == 4 and math.abs(-4) == 4)
assert(math.max(1, 5, 3) == 5 and math.min(4, 2) == 2)
assert(math.sqrt(16) == 4.0 and math.huge > 1e308 and -math.huge < -1e308)
assert(math.tointeger(3.0) == 3 and math.tointeger(3.5) == nil)
assert(math.fmod(7, 3) == 1 and math.ult(1, -1))
math.randomseed(1)
local r = math.random(10)
assert(r >= 1 and r <= 10)
local f = math.random()
assert(f >= 0 and f < 1)

assert(tonumber("0x10") == 16 and tonumber("10", 2) == 2 and tonumber("z", 36) == 35)
assert(tonumber("1e2") == 100.0 and tonumber("abc") == nil)
assert(tostring(1.0) == "1.0" and tostring(10) == "10" and tostring(nil) == "nil")

assert(utf8.char(72, 228, 8364) == "H\u{E4}\u{20AC}")
assert(utf8.len("H\u{E4}\u{20AC}") == 3)
assert(utf8.codepoint("\u{20AC}") == 8364)
local codes = {}
for _, cp in utf8.codes("ab") do
    codes[#codes + 1] = cp
end
assert(codes[1] == 97 and codes[2] == 98)

local fn = load("return 1 + ...")
assert(fn(41) == 42)
local bad, msg = load("return +")
assert(bad == nil and type(msg) == "string")
local env = {x = 5}
assert(load("return x", "chunk", "t", env)() == 5)
local dumped = string.dump(function(n) return n * 2 end)
assert(load(dumped)(21) == 42)

assert(type(os.time()) == "number" and type(os.clock()) == "number")
assert(os.getenv("MX_NO_SUCH_VARIABLE_FOR_TESTS") == nil)

print("ok")
