assert(string.len("abc") == 3 and ("abc"):upper() == "ABC" and ("ABC"):lower() == "abc")
assert(("abc"):sub(2) == "bc" and ("abc"):sub(-1) == "c" and ("abc"):sub(2, 1) == "")
assert(("ab"):rep(3) == "ababab" and ("ab"):rep(3, ",") == "ab,ab,ab")
assert(("abc"):reverse() == "cba" and ("abc"):byte(2) == 98 and string.char(72, 105) == "Hi")
assert(string.format("%d %s %5.2f %x %q", 42, "s", 3.14159, 255, "a\nb") == '42 s  3.14 ff "a\\\nb"')
assert(string.format("%5s|%-5s|", "ab", "cd") == "   ab|cd   |")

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

local packed = string.pack("<i4", 258)
assert(#packed == 4 and packed:byte(1) == 2 and packed:byte(2) == 1)
assert(string.unpack("<i4", packed) == 258)

local t = {5, 2, 8, 1}
table.sort(t)
assert(table.concat(t, ",") == "1,2,5,8")
table.sort(t, function(x, y) return x > y end)
assert(table.concat(t, ",") == "8,5,2,1")
table.insert(t, 3)
table.insert(t, 1, 9)
assert(table.concat(t, ",") == "9,8,5,2,1,3")
assert(table.remove(t) == 3 and table.remove(t, 1) == 9)
assert(table.concat(t, ",") == "8,5,2,1")
assert(select("#", table.unpack({1, 2, 3})) == 3)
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
