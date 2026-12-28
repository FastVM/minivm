local x = 12345
local function rand(n)
    x = x * 16807 % 2147483647
    return x % n
end

local Agenda = {}
Agenda.__index = Agenda

local function before(a, b)
    if a.time ~= b.time then
        return a.time < b.time
    else
        return a.serial < b.serial
    end
end

function Agenda:push(event)
    local heap = self.heap
    self.serial = self.serial + 1
    event.serial = self.serial
    self.size = self.size + 1
    local at = self.size
    while at > 1 and before(event, heap[at // 2]) do
        heap[at] = heap[at // 2]
        at = at // 2
    end
    heap[at] = event
end

function Agenda:pop()
    local heap, size = self.heap, self.size
    local top, last = heap[1], heap[size]
    size = size - 1
    self.size = size
    local at = 1
    while at * 2 <= size do
        local child = at * 2
        if child < size and before(heap[child + 1], heap[child]) then
            child = child + 1
        end
        if not before(heap[child], last) then
            break
        end
        heap[at] = heap[child]
        at = child
    end
    heap[at] = last
    return top
end

local Station = {}
Station.__index = Station

function Station.new(servers, mean)
    return setmetatable({free = servers, mean = mean, first = nil, last = nil, waiting = 0, longest = 0, served = 0}, Station)
end

function Station:start(agenda, now, customer)
    self.free = self.free - 1
    agenda:push({time = now + 1 + rand(self.mean * 2), kind = "done", station = self, customer = customer})
end

function Station:arrive(agenda, now, customer)
    customer.since = now
    if self.free > 0 then
        self:start(agenda, now, customer)
    else
        if self.last then
            self.last.next = customer
        else
            self.first = customer
        end
        self.last = customer
        self.waiting = self.waiting + 1
        if self.waiting > self.longest then
            self.longest = self.waiting
        end
    end
end

function Station:finish(agenda, now)
    self.free = self.free + 1
    self.served = self.served + 1
    local customer = self.first
    if customer then
        self.first = customer.next
        if not self.first then
            self.last = nil
        end
        customer.next = nil
        self.waiting = self.waiting - 1
        customer.waited = customer.waited + now - customer.since
        self:start(agenda, now, customer)
    end
end

local agenda = setmetatable({heap = {}, size = 0, serial = 0}, Agenda)
local stations = {}
for i = 1, 8 do
    stations[i] = Station.new(1 + i % 3, 20 + 13 * i)
end
local arrivals, left, waited, slowest, now = 0, 0, 0, 0, 0
agenda:push({time = 0, kind = "arrive"})
while agenda.size > 0 do
    local event = agenda:pop()
    now = event.time
    if event.kind == "arrive" then
        arrivals = arrivals + 1
        stations[rand(8) + 1]:arrive(agenda, now, {born = now, since = now, waited = 0, hops = 1 + rand(5)})
        if arrivals < 150000 then
            agenda:push({time = now + 1 + rand(70), kind = "arrive"})
        end
    else
        local customer = event.customer
        event.station:finish(agenda, now)
        customer.hops = customer.hops - 1
        if customer.hops > 0 then
            stations[rand(8) + 1]:arrive(agenda, now, customer)
        else
            left = left + 1
            waited = waited + customer.waited
            slowest = math.max(slowest, now - customer.born)
        end
    end
end
local longest, served = 0, 0
for i = 1, 8 do
    longest = longest + stations[i].longest
    served = served + stations[i].served
end
print(now, arrivals, left, waited, slowest, longest, served)
