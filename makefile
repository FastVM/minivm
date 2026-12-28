
CC ?= cc

NO_CROSSJUMPING := ${shell ${CC} -fno-crossjumping -E -x c /dev/null -o /dev/null 2>/dev/null && echo -fno-crossjumping}
ALIGN_LABELS := ${shell ${CC} -Werror -falign-labels=32 -c -x c /dev/null -o /dev/null 2>/dev/null && echo -falign-labels=32}

LTO ?= -flto=auto -ffat-lto-objects

OPT ?= -O3 -fno-math-errno -fno-trapping-math -fno-stack-protector ${NO_CROSSJUMPING} ${ALIGN_LABELS} ${LTO}
OPT_WARM ?= -O3 -fno-math-errno -fno-trapping-math -fno-stack-protector ${LTO}
OPT_COLD ?= -Os -fno-math-errno -fno-trapping-math -fno-stack-protector ${LTO}

DEFINES ?= -DNDEBUG

EXE ?=


LIBM ?= YES
LIBM_NO :=
LIBM_YES := -lm
LIBM_FLAGS := ${LIBM_${LIBM}}

LIBDL ?= -ldl
STATIC ?=

CMOD_CFLAGS_ := -DMX_CMOD_SUPPORTED=1
CMOD_LDFLAGS_ := -rdynamic
CMOD_CFLAGS := ${CMOD_CFLAGS_${STATIC}}
CMOD_LDFLAGS := ${CMOD_LDFLAGS_${STATIC}}

PREFIX ?= /usr/local
DESTDIR ?=

COMMON_CFLAGS := ${DEFINES} ${CMOD_CFLAGS} -fvisibility=hidden ${CFLAGS}

BASE_CFLAGS := ${OPT} ${COMMON_CFLAGS}
BASE_LDFLAGS := ${OPT} ${LDFLAGS} ${LIBM_FLAGS} ${LIBDL} ${CMOD_LDFLAGS} ${STATIC}

SRCS := ${shell find src -name '*.c'}
MAIN_OBJS = ${SRCS:%.c=build/obj/%.o}

MAIN_DEPS = ${SRCS:%.c=build/dep/%.dep}

LIB_OBJS = ${filter-out build/obj/src/cli/%,${MAIN_OBJS}}

PROC_SRCS := ${wildcard test/proc/*.c}
PROC_HDRS := ${wildcard test/proc/*.h}
FUZZ_SRCS := ${wildcard test/fuzz/*.c} ${PROC_SRCS}
FUZZ_HDRS := ${wildcard test/fuzz/*.h} ${PROC_HDRS}
BENCH_SRCS := ${wildcard test/bench/*.c} ${PROC_SRCS}
BENCH_HDRS := ${wildcard test/bench/*.h} ${PROC_HDRS}

WARM_SRCS := ${filter-out src/jit/rt.c,${filter src/lua/front/% src/ir/% src/version/lower.c src/jit/%,${SRCS}}}
COLD_SRCS := ${filter src/cli/% src/lua/rt/lib/% src/lua/rt/api/% src/lua/rt/trace.c src/lua/rt/lua.c src/value/error.c src/lua/rt/meta.c src/lua/rt/prim.c src/lua/rt/cont.c src/lua/rt/pattern.c,${SRCS}}
HOT_SRCS := src/jit/rt.c src/lua/rt/lib/lib_string.c src/lua/rt/lib/lib_pack.c src/lua/rt/lib/lib_table.c src/lua/rt/pattern.c src/lua/rt/lib/lib_base.c src/lua/rt/lib/lib_math.c src/lua/rt/meta.c src/lua/rt/prim.c
WARM_OBJS = ${WARM_SRCS:%.c=build/obj/%.o}
COLD_OBJS = ${filter-out ${WARM_OBJS} ${HOT_SRCS:%.c=build/obj/%.o},${COLD_SRCS:%.c=build/obj/%.o}}

${WARM_OBJS}: BASE_CFLAGS := ${OPT_WARM} ${COMMON_CFLAGS}
${COLD_OBJS}: BASE_CFLAGS := ${OPT_COLD} ${COMMON_CFLAGS}

CMOD_SRCS := ${wildcard test/cmod/*.c}
CMOD_LIBS = ${CMOD_SRCS:test/cmod/%.c=build/cmod/%.so}

default: all

all: minivm fuzz bench lib

minivm: build/bin/minivm${EXE}

lib: build/lib/libminivm.a

fuzz: build/bin/minivm-fuzz${EXE}

bench: build/bin/minivm-bench${EXE}

bench-c: build/bin/kernels-gcc-O0${EXE} build/bin/kernels-gcc-O2${EXE} build/bin/kernels-gcc-O3${EXE} build/bin/kernels-clang-O2${EXE} build/bin/kernels-clang-O3${EXE}

build/bin/kernels-gcc-O0${EXE}: KERNELS_CC := gcc -O0
build/bin/kernels-gcc-O2${EXE}: KERNELS_CC := gcc -O2
build/bin/kernels-gcc-O3${EXE}: KERNELS_CC := gcc -O3 -march=native
build/bin/kernels-clang-O2${EXE}: KERNELS_CC := clang -O2
build/bin/kernels-clang-O3${EXE}: KERNELS_CC := clang -O3 -march=native

build/bin/kernels-%${EXE}: test/bench/c/kernels.c test/bench/c/kernels.h src/value/val.h
	@mkdir -p ${dir ${@}}
	${KERNELS_CC} -o ${@} ${<} ${CFLAGS} ${LDFLAGS} ${LIBM_FLAGS}

embed: build/bin/minivm-embed${EXE}

build/bin/minivm-embed${EXE}: test/embed/embed.c test/embed/embed.h build/lib/libminivm.a ${wildcard include/*.h}
	@mkdir -p ${dir ${@}}
	${CC} -Iinclude -o ${@} ${<} build/lib/libminivm.a ${BASE_LDFLAGS} ${CFLAGS}

cmod: ${CMOD_LIBS}

build/cmod/%.so: test/cmod/%.c test/cmod/%.h ${wildcard include/*.h}
	@mkdir -p ${dir ${@}}
	${CC} -shared -fPIC -fvisibility=hidden -Iinclude -o ${@} ${<} ${CFLAGS}

clean: .dummy
	rm -rf build

install: build/bin/minivm .dummy
	install -d ${DESTDIR}${PREFIX}/bin
	install -m 755 build/bin/minivm ${DESTDIR}${PREFIX}/bin/minivm

build/lib/libminivm.a: ${LIB_OBJS}
	@mkdir -p ${dir ${@}}
	${AR} rcs ${@} ${LIB_OBJS}

build/bin/minivm-fuzz${EXE}: ${FUZZ_SRCS} ${FUZZ_HDRS}
	@mkdir -p ${dir ${@}}
	${CC} -o ${@} ${FUZZ_SRCS} ${OPT_COLD} ${DEFINES} ${CFLAGS} ${LDFLAGS} ${LIBM_FLAGS}

build/bin/minivm-bench${EXE}: ${BENCH_SRCS} ${BENCH_HDRS}
	@mkdir -p ${dir ${@}}
	${CC} -o ${@} ${BENCH_SRCS} ${OPT_COLD} ${DEFINES} ${CFLAGS} ${LDFLAGS} ${LIBM_FLAGS}

build/bin/minivm${EXE}: ${MAIN_OBJS}
	@mkdir -p ${dir ${@}}
	${CC} -o ${@} ${MAIN_OBJS} ${BASE_LDFLAGS}

${MAIN_OBJS}:
	@mkdir -p ${dir ${@}}
	@mkdir -p ${dir ${@:build/obj/%.o=build/dep/%.dep}}
	${CC} ${@:build/obj/%.o=%.c} -c -o ${@} ${BASE_CFLAGS}
	@${CC} ${@:build/obj/%.o=%.c} -MM -MP -MF ${@:build/obj/%.o=build/dep/%.dep} -MT ${@} ${BASE_CFLAGS}

include ${wildcard ${MAIN_DEPS}}

.dummy:
