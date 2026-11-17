local dir = arg[0]:match("^(.*)/[^/]*$") or "."

assert(require("string") == string and require("table") == table)
assert(type(package.path) == "string" and type(package.cpath) == "string")
assert(type(package.loaded) == "table" and type(package.preload) == "table")
assert(#package.searchers == 4)

package.preload.pre = function(name, extra)
    return {name = name, extra = extra}
end
local pre, how = require("pre")
assert(pre.name == "pre" and pre.extra == ":preload:" and how == ":preload:")
assert(require("pre") == pre)

package.path = dir .. "/mod/?.lua"
local sample, where = require("sample")
assert(sample.answer == 42 and where == dir .. "/mod/sample.lua")
assert(package.loaded.sample == sample)

assert(package.searchpath("sample", package.path) == dir .. "/mod/sample.lua")
local none, why = package.searchpath("nope", "a/?.x;b/?.y")
assert(none == nil and why == "no file 'a/nope.x'\n\tno file 'b/nope.y'")

package.path = "?.lua"
package.cpath = "?.so"
local ok, msg = pcall(require, "nope")
assert(not ok)
assert(msg == "module 'nope' not found:\n\tno field package.preload['nope']\n\tno file 'nope.lua'\n\tno file 'nope.so'")

local f, lerr, when = package.loadlib("libnope.so", "luaopen_nope")
assert(f == nil and type(lerr) == "string" and when == "absent")

print("ok")
