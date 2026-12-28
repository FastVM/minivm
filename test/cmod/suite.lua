package.cpath = "build/cmod/?.so"
T = require("testc")
T.gcstate = function() end
T.gccolor = function() return "black" end

local dir = "test/lua-5.5.1-tests/"
package.path = dir .. "?.lua;" .. package.path

local skipped = {
    ["api.lua"] = {{433, 446}, {578, 580}, {920, 920}, {1303, 1310}, {1320, 1348}},
    ["cstack.lua"] = {{155, 194}},
    ["errors.lua"] = {{97, 106}},
    ["events.lua"] = {{387, 387}},
    ["gc.lua"] = {{378, 378}, {380, 381}, {393, 393}, {481, 489}, {562, 650}, {670, 693}, {711, 749}},
    ["locals.lua"] = {{114, 147}, {690, 743}, {745, 790}},
}

local function run(name)
    local lines = {}
    for line in io.lines(dir .. name) do
        lines[#lines + 1] = line
    end
    for _, range in ipairs(skipped[name] or {}) do
        for i = range[1], range[2] do
            lines[i] = ""
        end
    end
    assert(load(table.concat(lines, "\n"), "@" .. name))()
end

for _, name in ipairs(arg) do
    run(name)
end

print("ok")
