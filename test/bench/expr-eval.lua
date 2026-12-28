local x = 12345
local function rand(n)
    x = x * 16807 % 2147483647
    return x % n
end

local names = {"a", "b", "c", "d"}
local function generate(depth)
    local pick = rand(10)
    if depth == 0 or pick < 2 then
        if rand(2) == 0 then
            return names[rand(4) + 1]
        else
            return tostring(rand(100))
        end
    elseif pick == 2 then
        return "-" .. generate(depth - 1)
    elseif pick < 5 then
        return "(" .. generate(depth - 1) .. ")"
    else
        local ops = {" + ", " - ", " * "}
        local op = ops[rand(3) + 1]
        local left = generate(depth - 1)
        return "(" .. left .. op .. generate(depth - 1) .. ")"
    end
end

local Parser = {}
Parser.__index = Parser

function Parser:peek()
    while self.text:byte(self.at) == 32 do
        self.at = self.at + 1
    end
    return self.text:byte(self.at)
end

function Parser:factor()
    local c = self:peek()
    if c == 40 then
        self.at = self.at + 1
        local node = self:sum()
        self:peek()
        self.at = self.at + 1
        return node
    elseif c == 45 then
        self.at = self.at + 1
        return {kind = "neg", left = self:factor()}
    elseif c >= 97 then
        self.at = self.at + 1
        return {kind = "var", slot = c - 96}
    else
        local value = 0
        while c and c >= 48 and c <= 57 do
            value = value * 10 + c - 48
            self.at = self.at + 1
            c = self.text:byte(self.at)
        end
        return {kind = "num", value = value}
    end
end

function Parser:product()
    local left = self:factor()
    while self:peek() == 42 do
        self.at = self.at + 1
        left = {kind = "mul", left = left, right = self:factor()}
    end
    return left
end

function Parser:sum()
    local left = self:product()
    local c = self:peek()
    while c == 43 or c == 45 do
        self.at = self.at + 1
        local kind = "add"
        if c == 45 then
            kind = "sub"
        end
        left = {kind = kind, left = left, right = self:product()}
        c = self:peek()
    end
    return left
end

local function eval(node, env)
    local kind = node.kind
    if kind == "num" then
        return node.value
    elseif kind == "var" then
        return env[node.slot]
    elseif kind == "add" then
        return eval(node.left, env) + eval(node.right, env)
    elseif kind == "sub" then
        return eval(node.left, env) - eval(node.right, env)
    elseif kind == "mul" then
        return eval(node.left, env) * eval(node.right, env)
    else
        return -eval(node.left, env)
    end
end

local function fold(node)
    if node.left then
        node.left = fold(node.left)
        if node.right then
            node.right = fold(node.right)
        end
        if node.left.kind == "num" and (not node.right or node.right.kind == "num") then
            return {kind = "num", value = eval(node, nil)}
        end
    end
    return node
end

local function size(node)
    local n = 1
    if node.left then
        n = n + size(node.left)
    end
    if node.right then
        n = n + size(node.right)
    end
    return n
end

local texts, length = {}, 0
for i = 1, 3000 do
    texts[i] = generate(8)
    length = length + #texts[i]
end

local nodes, sum = 0, 0
for i = 1, #texts do
    local parser = setmetatable({text = texts[i], at = 1}, Parser)
    local tree = fold(parser:sum())
    nodes = nodes + size(tree)
    for round = 1, 200 do
        sum = (sum * 31 + eval(tree, {round, i, round - i, 7})) & 0xffffffff
    end
end
print(length, nodes, sum)
