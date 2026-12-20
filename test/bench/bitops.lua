local n = 2000000
local sieve = {}
for i = 1, n // 64 + 1 do
    sieve[i] = 0
end
local primes = 0
for i = 2, n do
    if sieve[(i >> 6) + 1] & (1 << (i & 63)) == 0 then
        primes = primes + 1
        for j = i * i, n, i do
            sieve[(j >> 6) + 1] = sieve[(j >> 6) + 1] | (1 << (j & 63))
        end
    end
end
local x = 88172645463325252
local mix = 0
for _ = 1, 60000000 do
    x = x ~ (x << 13)
    x = x ~ (x >> 7)
    x = x ~ (x << 17)
    mix = mix + (x & 0xff)
end
print(primes, mix)
