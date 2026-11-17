
CC ?= cc

NO_CROSSJUMPING := ${shell ${CC} -fno-crossjumping -E -x c /dev/null -o /dev/null 2>/dev/null && echo -fno-crossjumping}
ALIGN_LABELS := ${shell ${CC} -Werror -falign-labels=16 -c -x c /dev/null -o /dev/null 2>/dev/null && echo -falign-labels=16}

OPT ?= -O3 -fno-math-errno -fno-trapping-math -fno-stack-protector ${NO_CROSSJUMPING} ${ALIGN_LABELS}
OPT_COLD ?= -Os -fno-math-errno -fno-trapping-math -fno-stack-protector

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

COLD_SRCS := ${filter src/lua/front/% src/jit/% src/cli/% src/lua/rt/lib/% src/lua/rt/api/% src/ir/% src/version/lower.c src/lua/rt/trace.c src/lua/rt/lua.c src/value/error.c src/lua/rt/meta.c src/lua/rt/prim.c src/lua/rt/cont.c src/lua/rt/pattern.c,${SRCS}}
HOT_SRCS := src/jit/rt.c src/lua/rt/lib/lib_string.c src/lua/rt/lib/lib_table.c
COLD_OBJS = ${filter-out ${HOT_SRCS:%.c=build/obj/%.o},${COLD_SRCS:%.c=build/obj/%.o}}

${COLD_OBJS}: BASE_CFLAGS := ${OPT_COLD} ${DEFINES} ${CFLAGS}

default: all

all: minivm

minivm: build/bin/minivm${EXE}

lib: build/lib/libminivm.a

clean: .dummy
	rm -rf build

install: build/bin/minivm .dummy
	install -d ${DESTDIR}${PREFIX}/bin
	install -m 755 build/bin/minivm ${DESTDIR}${PREFIX}/bin/minivm

build/lib/libminivm.a: ${LIB_OBJS}
	@mkdir -p ${dir ${@}}
	${AR} rcs ${@} ${LIB_OBJS}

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
