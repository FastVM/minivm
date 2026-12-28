------------------------------------------------------------------------------
-- Lua SciMark (2010-03-15).
--
-- A literal translation of SciMark 2.0a, written in Java and C.
-- Credits go to the original authors Roldan Pozo and Bruce Miller.
-- See: http://math.nist.gov/scimark2/
------------------------------------------------------------------------------
local function array()
  return {}
end

local lib = {
  RANDOM_SEED = 101009, -- Must be odd.
  darray = array,
  iarray = array,
}

local Rm, Rj = {}, 1
for i=1,17 do Rm[i] = 0 end
function lib.rand_init(seed)
  Rj = 1
  for i=17,1,-1 do
    seed = (seed*9069) % (2^31)
    Rm[i] = seed
  end
end

local function rand()
  local j, m = Rj, Rm
  local h = j - 5
  if h < 1 then h = h + 17 end
  local k = m[h] - m[j]
  if k < 0 then k = k + 2147483647 end
  m[j] = k
  if j < 17 then Rj = j + 1 else Rj = 1 end
  return k * (1.0/2147483647.0)
end
lib.rand = rand

function lib.random_vector(n)
  local v = {}
  for x=1,n do v[x] = rand() end
  return v
end

function lib.random_matrix(m, n)
  local a = {}
  for y=1,m do
    local v = {}
    a[y] = v
    for x=1,n do v[x] = rand() end
  end
  return a
end

function lib.matrix_alloc(m, n)
  local a = {}
  for y=1,m do a[y] = {} end
  return a
end

function lib.matrix_copy(dst, src, m, n)
  for y=1,m do
    local vd, vs = dst[y], src[y]
    for x=1,n do vd[x] = vs[x] end
  end
end

return lib
