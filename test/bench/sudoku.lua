local x = 12345
local function rand(n)
    x = x * 16807 % 2147483647
    return x % n
end

local function shuffle(list)
    for i = #list, 2, -1 do
        local j = rand(i) + 1
        list[i], list[j] = list[j], list[i]
    end
end

local function puzzle(clues)
    local digits, order, cells = {}, {}, {}
    for i = 1, 9 do
        digits[i] = i
    end
    shuffle(digits)
    for i = 0, 80 do
        local row, col = i // 9, i % 9
        order[i + 1] = i + 1
        cells[i + 1] = digits[(row * 3 + row // 3 + col) % 9 + 1]
    end
    shuffle(order)
    for i = clues + 1, 81 do
        cells[order[i]] = 0
    end
    return cells
end

local count_of = {[0] = 0}
for mask = 1, 511 do
    count_of[mask] = count_of[mask >> 1] + (mask & 1)
end

local Board = {}
Board.__index = Board

function Board.new(cells)
    local self = setmetatable({cells = cells, rows = {}, cols = {}, boxes = {}, visits = 0, found = 0}, Board)
    for i = 1, 9 do
        self.rows[i], self.cols[i], self.boxes[i] = 511, 511, 511
    end
    for i = 0, 80 do
        if cells[i + 1] ~= 0 then
            self:flip(i, 1 << (cells[i + 1] - 1))
        end
    end
    return self
end

function Board:flip(i, bit)
    local row, col = i // 9 + 1, i % 9 + 1
    local box = (row - 1) // 3 * 3 + (col - 1) // 3 + 1
    self.rows[row] = self.rows[row] ~ bit
    self.cols[col] = self.cols[col] ~ bit
    self.boxes[box] = self.boxes[box] ~ bit
end

function Board:solve(limit)
    local cells, rows, cols, boxes = self.cells, self.rows, self.cols, self.boxes
    local best, at, free = 10, -1, 0
    self.visits = self.visits + 1
    for i = 0, 80 do
        if cells[i + 1] == 0 then
            local row, col = i // 9, i % 9
            local mask = rows[row + 1] & cols[col + 1] & boxes[row // 3 * 3 + col // 3 + 1]
            local count = count_of[mask]
            if count < best then
                best, at, free = count, i, mask
                if count <= 1 then
                    break
                end
            end
        end
    end
    if at < 0 then
        self.found = self.found + 1
        return self.found >= limit
    end
    while free ~= 0 do
        local bit = free & -free
        free = free ~ bit
        cells[at + 1] = count_of[bit - 1] + 1
        self:flip(at, bit)
        local is_done = self:solve(limit)
        self:flip(at, bit)
        cells[at + 1] = 0
        if is_done then
            return true
        end
    end
    return false
end

local visits, found = 0, 0
for i = 1, 400 do
    local board = Board.new(puzzle(24 + i % 8))
    board:solve(40)
    visits = visits + board.visits
    found = found + board.found
end
print(visits, found)
