local ADDI <const> = 1
local JZ <const> = 2
local ANDI <const> = 3
local JMP <const> = 4
local SHRI <const> = 5
local MULI <const> = 6
local ADD <const> = 7
local MOVE <const> = 8
local LOADK <const> = 9
local JGE <const> = 10
local HALT <const> = 11

local function run(code, r)
    local pc, count = 1, 0
    while true do
        local op, a, b, c = code[pc], code[pc + 1], code[pc + 2], code[pc + 3]
        pc = pc + 4
        count = count + 1
        if op == ADDI then
            r[a] = r[b] + c
        elseif op == JZ then
            if r[a] == 0 then
                pc = c
            end
        elseif op == ANDI then
            r[a] = r[b] & c
        elseif op == JMP then
            pc = c
        elseif op == SHRI then
            r[a] = r[b] >> c
        elseif op == MULI then
            r[a] = r[b] * c
        elseif op == ADD then
            r[a] = r[b] + r[c]
        elseif op == MOVE then
            r[a] = r[b]
        elseif op == LOADK then
            r[a] = c
        elseif op == JGE then
            if r[a] >= r[b] then
                pc = c
            end
        elseif op == HALT then
            return count
        end
    end
end

local program = {
    { LOADK, 1, 0, 1 },
    { LOADK, 3, 0, 0 },
    { LOADK, 6, 0, 0 },
    { MOVE, 4, 1, 0 },
    { LOADK, 7, 0, 0 },
    { ADDI, 5, 4, -1 },
    { JZ, 5, 0, 17 },
    { ANDI, 5, 4, 1 },
    { JZ, 5, 0, 14 },
    { MULI, 4, 4, 3 },
    { ADDI, 4, 4, 1 },
    { ADDI, 7, 7, 1 },
    { JMP, 0, 0, 6 },
    { SHRI, 4, 4, 1 },
    { ADDI, 7, 7, 1 },
    { JMP, 0, 0, 6 },
    { ADD, 3, 3, 7 },
    { JGE, 6, 7, 20 },
    { MOVE, 6, 7, 0 },
    { ADDI, 1, 1, 1 },
    { JGE, 2, 1, 4 },
    { HALT, 0, 0, 0 },
}

local code = {}
for _, ins in ipairs(program) do
    local op, a, b, c = table.unpack(ins)
    if op == JZ or op == JMP or op == JGE then
        c = c * 4 - 3
    end
    table.move({ op, a, b, c }, 1, 4, #code + 1, code)
end
local regs = { 0, 200000, 0, 0, 0, 0, 0 }
local count = run(code, regs)
print(count, regs[3], regs[6])
