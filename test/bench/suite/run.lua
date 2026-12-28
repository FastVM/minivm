local root = "test/bench/suite/"

local scales = {
    array3d = 180,
    binarytrees = 2,
    bounce = 100000,
    chamenos = 1000000,
    coroutine_ring = 3300000,
    fannkuch_redux = 45,
    fasta = 40,
    heapsort = 1000000,
    jsonlua_decode = 200,
    jsonlua_encode = 10,
    knucleotide = 1,
    life = 2000,
    mandelbrot = 2000,
    meteor = 1,
    nbody = 10,
    nsieve = 9,
    partialsums = 2000000,
    pidigits = 1150,
    queens = 7000,
    quicksort = 1000000,
    ray = 128,
    recursive_ack = 10,
    recursive_fib = 37,
    revcomp = 45,
    richards = 30,
    scimark_fft = 2500,
    scimark_lu = 450,
    scimark_mc = 13000000,
    scimark_sor = 3100,
    scimark_sparse = 12000,
    series = 2,
    spectralnorm = 2,
    table_cmpsort = 100000,
}

local name = arg[0] and arg[0]:match("([^/]+)%.lua$")
if name then
    package.path = root .. name .. "/?.lua;" .. root .. "lualibs/?.lua;" .. package.path
    unpack = unpack or table.unpack
    loadstring = loadstring or load
    if not pcall(require, "table.new") then
        table.new = table.create
        package.loaded["table.new"] = table.new
    end
    if not pcall(require, "table.clear") then
        function table.clear(t)
            for k in pairs(t) do
                t[k] = nil
            end
        end
        package.loaded["table.clear"] = table.clear
    end

    local null = assert(io.open("/dev/null", "wb"))
    function io.write_devnull(...)
        return null:write(...)
    end

    dofile(arg[0])
    for _ = 1, REPS or 1 do
        run_iter(scales[name] or 1)
    end
    os.exit(0)
end
