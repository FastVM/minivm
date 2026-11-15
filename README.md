![The MiniVM logo, a blueish grey brick (or maybe a can of tuna if you are a cat)](res/MiniVM.svg)

# MiniVM

MiniVM is an implementation of Lua 5.5, written in C11. It needs nothing beyond libc, libm and libdl. This is version 0.1.0.

It specializes code on the types it actually sees, using lazy basic block versioning (the technique behind Ruby's YJIT), and runs the specialized code as direct-threaded code. On x86-64 Linux, a JIT compiles the hot specialized code to machine code. Everywhere else, and on platforms that forbid generating machine code at runtime, the interpreter runs alone. On the benchmarks below it is 6.7x faster than reference Lua 5.5.1 on small programs and 2.5x faster on real ones.

## Performance

Each number compares MiniVM's time with another interpreter's, as a geometric mean over the benchmarks. Memory is peak RSS, compared the same way.

| Compared with | Micro-benchmarks | Real programs | All | Peak memory |
| --- | --- | --- | --- | --- |
| Lua 5.5.1 | 6.7x faster | 2.5x faster | 5.5x faster | 1.6x as much |
| LuaJIT 2.1 interpreter (`-joff`) | 4.3x faster | 1.6x faster | 3.8x faster | 1.4x as much |
| LuaJIT 2.1 with its JIT | 1.4x faster | 1.8x faster | 1.4x faster | 1.4x as much |

There are 29 micro-benchmarks and 7 real programs: the fennel compiler, the tl (Teal) type checker, json.lua, lulpeg, serpent, inspect and etlua. LuaJIT runs 28 and 4 of them. inspect, lulpeg and serpent use Lua 5.3 syntax, and `deep-rec` recurses deeper than LuaJIT's stack allows.

`strcat-accum` builds a string with `s = s .. x` in a loop, which MiniVM does with ropes in about 1% of the time. Without it, MiniVM is 6.0x faster than Lua 5.5.1 on micro-benchmarks, 3.8x faster than LuaJIT's interpreter, and 1.2x faster than LuaJIT's JIT.

tl is the program where MiniVM gains least: it is only slightly faster than Lua 5.5.1, because most of its time goes to the parser, the garbage collector and table inserts rather than to the code the JIT compiles.

Times in milliseconds, best of 5 runs:

| Benchmark | MiniVM | Lua 5.5.1 | LuaJIT `-joff` | LuaJIT |
| --- | ---: | ---: | ---: | ---: |
| `branchy` | 106 | 485 | 617 | 314 |
| `calls-callable` | 40 | 237 | 207 | 30 |
| `calls-mono` | 40 | 688 | 379 | 40 |
| `calls-poly` | 20 | 258 | 192 | 30 |
| `closure-churn` | 86 | 374 | 279 | 273 |
| `concat` | 30 | 309 | 167 | 76 |
| `coro-pingpong` | 268 | 471 | 157 | 212 |
| `deep-rec` | 172 | 375 | - | - |
| `fannkuch` | 20 | 106 | 81 | 20 |
| `gc-churn` | 25 | 268 | 172 | 10 |
| `gc-strings` | 40 | 329 | 232 | 131 |
| `gc-survivors` | 45 | 299 | 111 | 76 |
| `list-deep` | 274 | 331 | 260 | 239 |
| `loop-math` | 86 | 1046 | 764 | 81 |
| `mandel` | 20 | 227 | 147 | 20 |
| `mixed-arith` | 30 | 364 | 187 | 71 |
| `nbody` | 157 | 1587 | 1001 | 141 |
| `poly-return` | 30 | 248 | 131 | 30 |
| `rec-mutual` | 157 | 536 | 364 | 40 |
| `spectralnorm` | 25 | 283 | 192 | 15 |
| `strbuild` | 35 | 66 | 56 | 46 |
| `strcat-accum` | 5 | 809 | 592 | 861 |
| `table-churn` | 233 | 678 | 546 | 400 |
| `table-hash` | 15 | 213 | 126 | 30 |
| `table-oldmut` | 25 | 162 | 142 | 15 |
| `table-pairs` | 86 | 289 | 56 | 51 |
| `table-rw` | 15 | 131 | 86 | 15 |
| `trees-large` | 3455 | 14677 | 8767 | 7705 |
| `trees-small` | 30 | 116 | 76 | 51 |
| etlua | 56 | 243 | 146 | 121 |
| fennel | 142 | 212 | 157 | 142 |
| inspect | 506 | 1845 | - | - |
| json.lua | 592 | 2494 | 1624 | 815 |
| lulpeg | 137 | 355 | - | - |
| serpent | 501 | 1144 | - | - |
| tl | 72 | 81 | 66 | 269 |

Each comparison ran MiniVM and the other interpreter interleaved, pinned to one core with `taskset`, and the three comparisons ran one after another. The MiniVM column is from the run against Lua 5.5.1. The machine may have had other work running, so single rows are less reliable than the geometric means. The harness checks for exit every 5 ms, so times under about 50 ms are only accurate to that.

The JIT compiles a block of code once it has run 10 times, so it also adds memory: on the real programs, peak RSS is 1.13x what MiniVM uses with the JIT turned off (`MX_JIT=0`), and time is 0.63x.

The machine is an AMD Ryzen 9 7950X3D running Linux (KDE neon 24.04, based on Ubuntu 24.04), with GCC 13.3. Lua 5.5.1 is built with its own makefile (`-O2`), LuaJIT 2.1.1792588164 with its default `make`, and MiniVM with its default `make` (`-O3`). The benchmarks are in `test/bench/`, the real programs in `test/bench/real/`. To rerun a comparison, with CPython 3.12 or later:

```sh
make -C lua -s -j lua
BENCH_REPS=5 taskset -c 4 python3 test/bench/run.py --vs lua/lua
```

`--vs` takes any interpreter command, such as `--vs "luajit -joff"`. `--check` compares each benchmark's output with the other interpreter's instead of timing it.

## The JIT

The JIT is on by default on x86-64 Linux. Setting `MX_JIT=0` in the environment turns it off, and `MX_JIT_THRESHOLD=N` sets how many times a block must run before it is compiled (10 by default). If the JIT can't map executable memory, MiniVM runs without it.

## Building

```sh
git clone https://github.com/FastVM/minivm
cd minivm
make -j
```

This builds `build/bin/minivm`. It needs GCC or Clang, since the interpreter uses computed goto, and GNU Make. The REPL uses [isocline](https://github.com/daanx/isocline), which is included in `vendor/isocline`.

`make install` copies the binary to `$(PREFIX)/bin` and the C API headers to `$(PREFIX)/include/minivm`, so C modules build with `-I$(PREFIX)/include/minivm`. `PREFIX` defaults to `/usr/local`, and `DESTDIR` is prepended to both for staged installs.

## Usage

`minivm script.lua a b` runs `script.lua` with `a` and `b` in `arg`. With no script and none of `-e` or `-v`, MiniVM starts the REPL when standard input is a terminal, and otherwise runs standard input as a script.

The options are those of the reference `lua` command, plus `--ext`:

| Option | Meaning |
| --- | --- |
| `-e chunk` | Run the Lua text `chunk` |
| `-l mod` | `require` `mod` and store it in the global `mod` |
| `-l g=mod` | `require` `mod` and store it in the global `g` |
| `-i` | Start the REPL after everything else |
| `-v` | Print the version |
| `-W` | Turn warnings on |
| `-E` | Ignore `LUA_INIT`, `LUA_PATH` and `LUA_CPATH` |
| `--ext` | Enable MiniVM's extensions |
| `--` | Treat the next argument as the script |
| `-` | Run standard input as the script |

`LUA_INIT`, `LUA_PATH` and `LUA_CPATH`, and their `_5_5` forms, work as they do for `lua`. `require` loads Lua files and C modules built against the Lua 5.5 headers; `include/` has ABI-compatible versions of `lua.h`, `lauxlib.h`, `lualib.h` and `luaconf.h`.

## Extensions

`--ext` turns these on. They may change in later versions.

- `if` and `do` as expressions: `local x = if n > 0 then 'pos' else 'neg' end` and `local y = do local t = f(); t * 2 end`. An `if` with no matching branch is `nil`, and a `do` block's value is its last expression.
- `callcc(f)` calls `f(k)`, and calling `k(...)` makes `callcc` return `...` at once. Continuations are one-shot and escape-only: they work until `callcc` returns, and can't cross a C call. `callcci` is the same but accepts only functions, where `callcc` also accepts callable tables.
- `table.keys(t)` and `table.values(t)` return arrays of a table's keys or values.
- `unpack` is a global, as in Lua 5.1.
- `vm.stats()` returns a table of `versions` (the number of type-specialized block versions), `version_bytes` (the memory they use) and `heap_bytes`. `vm.gc()` forces a full collection, `vm.typename(v)` returns MiniVM's internal type name, `vm.version()` the version string, and `vm.setop(t, name, f)`, given a table `t`, replaces the handler of the operation `name` for every table.

## Compatibility

MiniVM implements Lua 5.5, including `global` declarations, named varargs, `<const>` and `<close>`, coroutines, metatables, weak tables, and the full standard library with patterns, `string.pack` and `string.dump`.

It passes 2180 of the 2183 [lua-Harness](https://fperrad.frama.io/lua-Harness/) tests that apply to Lua 5.5. Two of the other three expect binary chunks to start with the reference `\x1bLua` header, and one depends on the timezone and fails under reference Lua as well. Of the 30 files of the official Lua 5.5.1 test suite, run one at a time, 21 pass. Each file stops at its first difference, and [COMPATIBILITY.md](COMPATIBILITY.md) lists each one along with every other known difference.

## Limitations

- The JIT only targets x86-64 Linux. It maps one region that is writable and executable at once.
- Major garbage collections stop the program, so a large live heap means long pauses. `collectgarbage()` at a convenient moment, such as a loading screen, moves that pause there.
- MiniVM uses more memory than reference Lua: 1.6x the peak RSS on the benchmarks above, and 2.0x on the real programs, mostly for type-specialized and compiled code.
- When an allocation sized by the script fails (`string.rep`, `table.create`, `table.concat`, string buffers, `io.read`), MiniVM raises the catchable error `not enough memory`, as reference Lua does. Running out of memory anywhere else ends the process with `minivm: not enough memory`.
- It is tested on x86-64 Linux with GCC and Clang. Other architectures and macOS are untested, and MSVC and Windows aren't supported.

## How it works

The lexer and parser (`src/lua/front`) turn source into MiniVM's IR (`src/ir`), a graph of basic blocks. When a block runs, it is specialized on the types of the values it is entered with (`src/version`), and that version is lowered to direct-threaded code, which the interpreter (`src/run`) executes. An operation whose result type isn't known until it runs, such as a table read or a call, ends a version, and the next version is chosen once the type is known.

The JIT (`src/jit`) compiles a version once it has run often enough, together with the versions it leads to. Because each version already has fixed types, the compiled code needs few type checks: it keeps values in machine registers, inlines small Lua functions and common library functions, and turns the interpreter's inline caches (table slots, call targets, result types) into constants. The threaded code stays the source of truth, so compiled code can hand back to the interpreter at any point when something unexpected happens.

Values are in `src/value`. The garbage collector (`src/vm/gc.c`) is generational, with an Immix-style heap of blocks and lines, and it moves tables and closures out of sparse blocks during major collections. The standard library and the C API are in `src/lua/rt`.

## Reporting bugs

Open an issue with the smallest script that shows the problem and the output of `minivm -v`. Crashes are always bugs.

## License

MIT. See [LICENSE](LICENSE). isocline, in `vendor/isocline`, is MIT-licensed separately; see [its license](vendor/isocline/LICENSE).
