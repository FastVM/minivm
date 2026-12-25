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

for i = 1, 300 do
    assert(sample.add(i, i) == 2 * i)
    assert(not pcall(sample.fail, "loop", i))
end

print("ok")
