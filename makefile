
CC ?= cc

NO_CROSSJUMPING := ${shell ${CC} -fno-crossjumping -E -x c /dev/null -o /dev/null 2>/dev/null && echo -fno-crossjumping}
ALIGN_LABELS := ${shell ${CC} -Werror -falign-labels=32 -c -x c /dev/null -o /dev/null 2>/dev/null && echo -falign-labels=32}

LTO ?= -flto=auto -ffat-lto-objects

OPT ?= -O3 -fno-math-errno -fno-trapping-math -fno-stack-protector ${NO_CROSSJUMPING} ${ALIGN_LABELS} ${LTO}
OPT_WARM ?= -O2 -fno-math-errno -fno-trapping-math -fno-stack-protector ${LTO}
OPT_COLD ?= -Os -fno-math-errno -fno-trapping-math -fno-stack-protector ${LTO}

DEFINES ?= -DNDEBUG

EXE ?=


LIBM ?= YES
LIBM_NO :=
LIBM_YES := -lm
LIBM_FLAGS := ${LIBM_${LIBM}}

LIBDL ?= -ldl
STATIC ?= -static

PREFIX ?= /usr/local
DESTDIR ?=

BASE_CFLAGS := ${OPT} ${DEFINES} ${CFLAGS}
BASE_LDFLAGS := ${OPT} ${LDFLAGS} ${LIBM_FLAGS} ${LIBDL} ${STATIC}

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

WARM_SRCS := ${filter src/lua/front/% src/ir/% src/version/lower.c,${SRCS}}
COLD_SRCS := ${filter src/jit/% src/cli/% src/lua/rt/lib/% src/lua/rt/api/% src/lua/rt/trace.c src/lua/rt/lua.c src/value/error.c src/lua/rt/meta.c src/lua/rt/prim.c src/lua/rt/cont.c src/lua/rt/pattern.c,${SRCS}}
HOT_SRCS := src/jit/rt.c src/lua/rt/lib/lib_string.c src/lua/rt/lib/lib_table.c src/lua/rt/pattern.c src/lua/rt/lib/lib_base.c src/lua/rt/lib/lib_math.c src/lua/rt/meta.c src/lua/rt/prim.c
WARM_OBJS = ${WARM_SRCS:%.c=build/obj/%.o}
COLD_OBJS = ${filter-out ${HOT_SRCS:%.c=build/obj/%.o},${COLD_SRCS:%.c=build/obj/%.o}}

${WARM_OBJS}: BASE_CFLAGS := ${OPT_WARM} ${DEFINES} ${CFLAGS}
${COLD_OBJS}: BASE_CFLAGS := ${OPT_COLD} ${DEFINES} ${CFLAGS}

default: all

all: minivm fuzz bench lib

minivm: build/bin/minivm${EXE}

lib: build/lib/libminivm.a

fuzz: build/bin/minivm-fuzz${EXE}

bench: build/bin/minivm-bench${EXE}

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
