local Animal = {}
Animal.__index = Animal

function Animal.new(name, legs)
    return setmetatable({name = name, legs = legs, steps = 0}, Animal)
end

function Animal:walk(n)
    self.steps = self.steps + n * self.legs
    return self.steps
end

function Animal:speed()
    return self.legs * 2
end

local Dog = setmetatable({}, {__index = Animal})
Dog.__index = Dog

function Dog.new(name)
    local d = Animal.new(name, 4)
    d.barks = 0
    return setmetatable(d, Dog)
end

function Dog:bark()
    self.barks = self.barks + 1
    return self.barks
end

function Dog:speed()
    return Animal.speed(self) + 3
end

local zoo = {}
for i = 1, 64 do
    if i % 3 == 0 then
        zoo[i] = Animal.new("a" .. i, 2)
    else
        zoo[i] = Dog.new("d" .. i)
    end
end
local total = 0
for round = 1, 8000000 do
    local a = zoo[round % 64 + 1]
    total = total + a:walk(round % 5) % 7 + a:speed()
    if a.bark then
        total = total + a:bark() % 3
    end
end
print(total)
