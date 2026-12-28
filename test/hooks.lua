
local log

local function name(info)
    if info.what == "main" then
        return "main"
    elseif info.name == nil then
        return info.what
    else
        return info.namewhat .. " " .. info.name
    end
end

local function hook(event, line)
    local info = debug.getinfo(2, "nSrt")
    assert(info.istailcall or event ~= "tail call")
    local vals = {}
    for i = info.ftransfer, info.ftransfer + info.ntransfer - 1 do
        local n, v = debug.getlocal(2, i)
        if type(v) == "function" or type(v) == "table" or type(v) == "thread" then
            v = type(v)
        end
        vals[#vals + 1] = tostring(v)
    end
    log[#log + 1] = event .. " " .. name(info) .. " (" .. table.concat(vals, ",") .. ")"
end

local function check(fn, want)
    log = {}
    debug.sethook(hook, "cr")
    pcall(fn)
    debug.sethook()
    local got = table.concat(log, "\n", 4, #log - 2)
    if got ~= want then
        error("got\n" .. got .. "\nexpected\n" .. want, 2)
    end
end

local function add(a, b)
    return a + b
end
local function many(...)
    return 1, ...
end
local function tail(x)
    return add(x, 1)
end
local obj = setmetatable({}, {
    __index = function(t, k) return k end,
    __newindex = function(t, k, v) rawset(t, k, v) end,
    __add = function(a, b) return 7 end,
    __call = function(self, x) return x end,
    __close = function() end,
    __eq = function() return true end,
    __concat = function() return "c" end,
})

check(function() local x, y = many(5, 6) return y end, [[
call upvalue many ()
return upvalue many (1,5,6)
return Lua (5)]])

check(function() return tail(4) end, [[
tail call Lua (4)
tail call Lua (4,1)
return Lua (5)]])

check(function() string.rep("a", 3) return select(2, 1, 2, 3) end, [[
call field rep (a,3)
return field rep (aaa)
call global select (2,1,2,3)
return global select (2,3)
return Lua (2,3)]])

check(function() local ok, e = pcall(error, "x") return e end, [[
call global pcall (function,x)
call C (x)
return global pcall (false,x)
return Lua (x)]])

check(function() local ok, v = xpcall(error, function(m) return m .. "!" end, "x") return v end, [[
call global xpcall (function,function,x)
call C (x)
call Lua (x)
return Lua (x!)
return global xpcall (false,x!)
return Lua (x!)]])

check(function() local a = obj.x obj.y = 1 local b = obj + 1 local c = obj(3) return a, b, c end, [[
call metamethod index (table,x)
return metamethod index (x)
call metamethod newindex (table,y,1)
call global rawset (table,y,1)
return global rawset (table)
return metamethod newindex ()
call metamethod add (table,1)
return metamethod add (7)
call upvalue obj (table,3)
return upvalue obj (3)
return Lua (x,7,3)]])

check(function() do local x <close> = obj end return obj .. "x" end, [[
call metamethod close ()
return metamethod close ()
call metamethod concat ()
return metamethod concat (c)
return Lua (c)]])

check(function() local t = {3, 1, 2} table.sort(t, function(a, b) return a < b end) return t[1] end, [[
call field sort (table,function)
call Lua (2,3)
return Lua (true)
call Lua (1,2)
return Lua (true)
return field sort ()
return Lua (1)]])

check(function() return (string.gsub("ab", "%w", function(c) return c .. c end)) end, [[
call field gsub (ab,%w,function)
call Lua (a)
return Lua (aa)
call Lua (b)
return Lua (bb)
return field gsub (aabb,2)
return Lua (aabb)]])

check(function() for k, v in pairs({1}) do end end, [[
call global pairs (table)
return global pairs (function,table,nil,nil)
call for iterator for iterator (table,nil)
return for iterator for iterator (1,1)
call for iterator for iterator (table,1)
return for iterator for iterator (nil)
return Lua ()]])

check(function() local f = coroutine.wrap(function(a) local b = coroutine.yield(a) return b end) f(1) f(2) end, [[
call field wrap (function)
return field wrap (function)
call local f (1)
return local f (1)
call local f (2)
return local f (2)
return Lua ()]])

check(function() local f = load("return 1") return f() end, [[
call global load (return 1)
return global load (function)
tail call main ()
return main (1)]])

print("ok")
