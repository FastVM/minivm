local cfg = {limits = {}}

local function arg_error(i)
    return math.max(cfg.missing, i)
end

local function index_error(i)
    local node = cfg.limits[i % 4]
    return node.value
end

local function arith_error(i)
    return cfg.limits.top + i
end

local function call_error(i)
    return undefined_handler(i)
end

local function lib_error(i)
    return string.rep(cfg, i)
end

local cases = {arg_error, index_error, arith_error, call_error, lib_error}
local count, total = 0, 0
for i = 1, 600000 do
    local ok, err = pcall(cases[i % 5 + 1], i)
    if not ok then
        count = count + 1
        total = total + #err
    end
end
print(count, total)
