local path = "build/cmod/sample.so"

local f, err, when = package.loadlib("build/cmod/missing.so", "luaopen_sample")
assert(f == nil and type(err) == "string" and when == "open")
f, err, when = package.loadlib(path, "luaopen_nothing")
assert(f == nil and type(err) == "string" and when == "init")
assert(package.loadlib(path, "luaopen_sample") == package.loadlib(path, "luaopen_sample"))

package.cpath = "build/cmod/?.so"
local sample, file = require("sample")
assert(file == path and sample.name == "sample" and sample.file == path)
assert(require("sample") == sample)

assert(sample.add(2, 3) == 5)
local ok, msg = pcall(sample.add, 2, "x")
assert(not ok and msg:find("bad argument #2 to '.-' %(number expected, got string%)"), msg)
ok, msg = pcall(sample.add, 2.5, 1)
assert(not ok and msg:find("number has no integer representation"), msg)

ok, msg = pcall(sample.fail, "this")
assert(not ok and msg == "failed with this and 7", msg)
ok, msg = pcall(function() sample.fail("that", 3) end)
assert(not ok and msg:find("cmod.lua:%d+: failed with that and 3$"), msg)
local token = {}
ok, msg = pcall(sample.raise, token)
assert(not ok and msg == token)

local step = sample.counter(10, 5)
assert(step() == 15 and step() == 20)
local other = sample.counter(1)
assert(other() == 2 and step() == 25)

assert(select("#", sample.apply(function(...) return ... end, 1, nil, 3)) == 3)
assert(sample.apply(string.rep, "ab", 3) == "ababab")
ok, msg = pcall(sample.apply, error, "inner", 0)
assert(not ok and msg == "inner")
ok, msg = pcall(sample.apply, sample.fail, "nested", 9)
assert(not ok and msg:find("failed with nested and 9$"), msg)
local co = coroutine.wrap(function()
    return pcall(sample.apply, coroutine.yield, 1)
end)
ok, msg = co()
assert(not ok and msg:find("yield"), msg)

local status, got = sample.try(function(a, b) return a + b end, 4, 5)
assert(status == 0 and got == 9)
status, got = sample.try(error, token)
assert(status ~= 0 and got == token)

local total, n = sample.sum({1, 2, 3.5})
assert(total == 6.5 and n == 3)
ok, msg = pcall(sample.sum, {1, {}})
assert(not ok and msg:find("number expected, got table"), msg)

local refs = {}
for i = 1, 20 do
    refs[i] = sample.keep({i})
end
collectgarbage()
for i = 20, 1, -1 do
    assert(sample.fetch(refs[i])[1] == i)
end
assert(sample.keep(nil) == -1)
local again = sample.keep("s")
assert(again == refs[1] and sample.fetch(again) == "s")

assert(sample.describe({}, "xyz", 42, 1.5) == "table:3:42:1.5:x:%")
local same, light = sample.self(sample.self)
assert(same == true and light == true)

local text, top = sample.repeated("abc", 3)
assert(text == "abc-0abc-1abc-2" and top == 3)
text, top = sample.repeated(("x"):rep(100), 5000)
assert(#text == 5000 * 101 + 18890 and top == 3 and text:sub(-5) == "-4999")

local function area(w, h) return w * h end
local code
code, status = sample.dump(area)
assert(status == 0 and code:sub(1, 4) == "\x1bLua" and load(code, "dumped", "b")(3, 4) == 12)
code, status = sample.dump(area, true)
status, f = sample.load(code, "b")
assert(status == 0 and f(5, 6) == 30)
status, msg = sample.load(code, "t")
assert(status == 3 and msg:find("attempt to load a binary chunk"), msg)
status, msg = sample.load("x = = 1")
assert(status == 3 and msg:find("^chunk:1: unexpected symbol near '='"), msg)
status, msg = sample.loadfile("/nonexistent/file")
assert(status == 6 and msg == "cannot open /nonexistent/file: No such file or directory", msg)

local function named(a, b, ...)
    return (sample.info(1))
end
assert(named() == ("named|local|Lua|test/cmod/cmod.lua|%d|%d|2|1"):format(debug.getinfo(named, "S").linedefined + 1, debug.getinfo(named, "S").linedefined))
assert(sample.info(0) == "info|field|C|[C]|-1|-1|0|1")
assert(sample.info(500) == nil)
local a, b, c = sample.arity(named)
assert(a == 2 and b == 1 and c == 2)
assert(sample.where(0) == "" and sample.where(1):find("cmod.lua:%d+: $"))
text = sample.trace()
assert(text:find("^trace\nstack traceback:\n\ttest/cmod/cmod.lua:%d+: in main chunk"), text)

local before, is_copied = sample.space()
assert(is_copied)
local mark = sample.box(1, 2)
sample.space(mark)
local now
now, is_copied = sample.space()
assert(now ~= before and is_copied)
sample.space(before)

local box = sample.box(41, token)
assert(type(box) == "userdata" and tostring(box):find("^sample.box: 0x"))
collectgarbage()
local value, kept, kind, size = box()
assert(value == 41 and kept == token and kind == -1 and size == 8)
ok, msg = pcall(getmetatable(box).__call, {})
assert(not ok and msg:find("sample.box expected, got table"), msg)
ok, msg = pcall(getmetatable(box).__call, io.stdout)
assert(not ok and msg:find("sample.box expected, got FILE*", 1, true), msg)

local file = sample.stream()
assert(io.type(file) == "file" and file:write("hello") == file and sample.position(file) == 5)
file:seek("set")
assert(file:read("a") == "hello")
local how, result = file:close()
assert(how == "closed by the module" and result == 0 and io.type(file) == "closed file")
file = assert(io.tmpfile())
file:write("abc")
assert(sample.position(file) == 3)
file:close()

local function walk()
    local x = 1
    x = x + 1
    return x
end
local first = debug.getinfo(walk, "S").linedefined
local lines, stop = sample.lines(walk)
assert(stop == nil and table.concat(lines, " ") == ("%d %d %d"):format(first + 1, first + 2, first + 3))
lines, stop = sample.lines(walk, first + 2)
assert(#lines == 2 and stop:find("stopped by the hook"))
assert(debug.gethook() == nil)

local len, shown, is_hex, is_bad = sample.convert(2.0)
assert(len == 4 and shown == "2.0" and is_hex == 16)
assert(sample.gc())
assert(sample.churn(200000) < collectgarbage("count") + 40000)

local summer = sample.summer()
co = coroutine.wrap(function() return "done", summer(2) end)
assert(co() == 2 and co(10) == 1)
ok, total = co(100)
assert(ok == "done" and total == 112 and summer(0) == 112)

local function pause(x) return coroutine.yield(x) end
local mapped = sample.map({1, 2, 3}, function(x) return x * 10 end)
assert(#mapped == 3 and mapped[3] == 30)
co = coroutine.wrap(function() return sample.map({5, 6, 7}, pause) end)
assert(co() == 5 and co("a") == 6 and co("b") == 7)
mapped = co("c")
assert(#mapped == 3 and table.concat(mapped) == "abc")
co = coroutine.wrap(function() return sample.map({5, 6}, coroutine.yield) end)
assert(co() == 5 and co("a") == 6 and table.concat(co("b")) == "ab")
co = coroutine.wrap(function()
    return sample.map({1, 2}, function(x) return sample.map({x, x}, pause)[2] end)
end)
assert(co() == 1 and co("p") == 1 and co("q") == 2 and co("r") == 2 and table.concat(co("s")) == "qs")

local st, err, closed, after = sample.status(function() error(token) end)
assert(st == 2 and err == token and closed == 2 and after == 0)

local addable = setmetatable({}, {__index = sample.raise, __add = coroutine.yield, __call = sample.apply})
ok, msg = pcall(function() return addable.x end)
assert(not ok and msg == addable)
co = coroutine.wrap(function() return addable + 1 end)
assert(co() == addable and co("sum") == "sum")
ok, msg = pcall(addable, 1)
assert(not ok)

for i = 1, 300 do
    assert(sample.add(i, i) == 2 * i)
    assert(not pcall(sample.fail, "loop", i))
end

print("ok")
