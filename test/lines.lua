
local function trace(src)
    local lines = {}
    local fn = assert(load(src, "=lines"))
    debug.sethook(function(event, line)
        lines[#lines + 1] = line
    end, "l")
    local ok, err = pcall(fn)
    debug.sethook()
    table.remove(lines, 1)
    table.remove(lines)
    return table.concat(lines, " "), tostring(err)
end

local function active(src)
    local lines = {}
    for line in pairs(debug.getinfo(assert(load(src, "=lines")), "L").activelines) do
        lines[#lines + 1] = line
    end
    table.sort(lines)
    return table.concat(lines, " ")
end

local cases = {
    {"local function foo()\nend\nfoo()\nA = 1\nA = 2", "2 3 2 4 5", "2 3 4 5"},
    {"--\nif nil then\n  A = 1\nelse\n  A = 2\nend\n", "2 5 6", "2 3 5 6"},
    {"A = 1\nrepeat\n  A = A + 1\nuntil A == 3\n", "1 3 4 3 4", "1 3 4"},
    {" do\n  return\nend\n", "2", "2 3"},
    {"local a\na = 1\nwhile a <= 3 do\n  a = a + 1\nend\n", "1 2 3 4 3 4 3 4 3 5", "1 2 3 4 5"},
    {"while math.sin(1) do\n  if math.sin(1)\n  then break\n  end\nend\nA = 1", "1 2 3 6", "1 2 3 4 6"},
    {"for i = 1, 3 do\n  A = i\nend\n", "1 2 1 2 1 2 1 3", "1 2 3"},
    {"for i = 3, 1, -1 do\n  A = i\nend\n", "1 2 1 2 1 2 1 3", "1 2 3"},
    {"for i = 1.5, 3 do\n  A = i\nend\n", "1 2 1 2 1 3", "1 2 3"},
    {"for i, v in pairs{1, 2} do\n  A = tostring(i) .. v\nend\n", "1 2 1 2 1 3", "1 2 3"},
    {"for i = 1, 4 do A = 1 end", "1 1 1 1", "1"},
    {"local b = {10}\nA = b[1]\n+\nb[1]\nb = 4", "1 3 4 3 4 5", "1 3 4 5"},
    {"local t = {a = {b = 1}}\nA = t\n.a\n.b\n", "1 3 4", "1 3 4"},
    {"local function f(...)\nreturn ...\nend\nA = f(\n1,\n2)\n", "3 4 5 6 4 2 6", "3 4 5 6"},
    {"local function f(...)\nreturn ...\nend\nreturn\nf(\n1,\n2)\n", "3 5 6 7 5 2", "3 5 6 7", "1"},
    {"local function f(x)\n  if x then\n    return 1\n  else\n    return 2\n  end\nend\nA = f(true)\nA = f(false)\n", "7 8 2 3 9 2 5", "7 8 9"},
    {"local x = 1\nif x\n==\n2\nthen\n  A = 1\nend\n", "1 4 7", "1 4 6 7"},
    {"local x = 1\nif x\n<\n2\nthen\n  A = 1\nend\n", "1 4 6 7", "1 4 6 7"},
    {"local x = 1\nA = x\nand\nx\nor\n2\n", "1 3 5 6", "1 3 5 6"},
    {"local x = 1\nA = not\nx\n", "1 3", "1 3"},
    {"local x = 1\nA = x == 1\nor\nx\n", "1 2 4", "1 2 4"},
    {"for i = 1, 3 do\n  if i == 2 then\n    goto continue\n  end\n  A = i\n  ::continue::\nend\n", "1 2 5 1 2 3 1 2 5 1 7", "1 2 3 5 7"},
    {"local t = {\n1,\n2,\na = 3,\nb = tostring(4),\n}\nA = t\n", "1 2 3 4 5 6 7", "1 2 3 4 5 6 7"},
    {"local t = {\n1,\n2,\n(function()\nreturn 1\nend)()\n}\n", "1 2 3 6 5 7", "1 2 3 6 7"},
    {"local a, b, c =\n1,\n2,\ntostring(3)\nA = a\n", "2 3 4 5", "2 3 4 5"},
    {"local s = 'x'\nA = s:upper()\n:lower()\n", "1 2 3", "1 2 3"},
    {"local s = 'x'\nA = s\n:upper(\n)\n", "1 3 4", "1 3 4"},
    {"local a = 1\nlocal b = -\na\nlocal c = #\n'x'\n", "1 2 5 4 5", "1 2 4 5"},
    {"local a = 1\nlocal function f()\n  return a\nend\na = f()\n", "1 4 5 3", "1 4 5"},
    {"do\n  local x <close> = setmetatable({}, {__close = function()\n    A = 1\n  end})\n  A = 2\nend\nA = 3\n", "2 4 2 4 5 3 4 7", "2 4 5 7"},
    {"local i = 0\nwhile true do\n  i = i + 1\n  if i > 2 then\n    break\n  end\nend\nA = i\n", "1 3 4 3 4 3 4 5 8", "1 3 4 5 6 8"},
    {"local i = 0\nrepeat\n  local x = i\n  i = i + 1\nuntil x > 1\nA = i\n", "1 3 4 5 3 4 5 3 4 5 6", "1 3 4 5 6"},
    {"for i = 1, 2 do\n  for j = 1, 2 do\n    A = i + j\n  end\nend\n", "1 2 3 2 3 2 1 2 3 2 3 2 1 5", "1 2 3 5"},
    {"local t = setmetatable({}, {__index = function(t, k)\n  return k\nend})\nA = t.x\nA = t.y\n", "1 3 1 4 2 5 2", "1 3 4 5"},
    {"local a = {}\na.x\n=\n1\na\n.y\n= 2\n", "1 4 7", "1 4 7"},
    {"A = 'a' ..\n'b' ..\ntostring(1)\n", "1 2 3 2 3", "1 2 3"},
    {"local x\nA = x\n.y\n", "1 3", "1 3", "lines:3: attempt to index a nil value (local 'x')"},
    {"local x\nx\n(\n1\n)\n", "1 2 5 3", "1 2 3 5", "lines:3: attempt to call a nil value (local 'x')"},
    {"local x\nA = 1\n+\nx\n", "1 3", "1 3 4", "lines:3: attempt to perform arithmetic on a nil value (local 'x')"},
    {"local x\nA = 1\n<\nx\n", "1 4", "1 4", "lines:4: attempt to compare number with nil"},
    {"local x = {}\nA = x.y\n.z\n", "1 2 3", "1 2 3", "lines:3: attempt to index a nil value (field 'y')"},
    {"error(\n'x'\n)\n", "1 3 1", "1 3", "lines:1: x"},
    {"for i\n=\n1\n,\n2\ndo\nA = i\nend\n", "3 5 6 7 1 7 1 8", "1 3 5 6 7 8"},
    {"for i = 1,\n'x' do\nend\n", "1 2", "1 2 3", "lines:2: bad 'for' limit (number expected, got string)"},
    {"for a in\n1\ndo\nend\n", "2 3", "2 3 4", "lines:2: attempt to call a number value (for iterator 'for iterator')"},
}

for i, case in ipairs(cases) do
    local lines, err = trace(case[1])
    local want = case[4] or "nil"
    assert(lines == case[2], i .. ": lines " .. lines .. ", expected " .. case[2])
    assert(err == want, i .. ": " .. err .. ", expected " .. want)
    local all = active(case[1])
    assert(all == case[3], i .. ": active lines " .. all .. ", expected " .. case[3])
end

print("ok")
