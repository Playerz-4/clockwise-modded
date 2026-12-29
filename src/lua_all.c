/* Lua 5.4.7 (src/lua, MIT license, see src/lua/lua.h) in one file, for the mods. Without everything that reaches outside:
 * no io, os, debug, package. The few loops in its library that count without running Lua code ask cw_lua_step() whether
 * there is time left, so that no mod can hang the pets (marked "Clockwise" in lstrlib.c, ltablib.c, lbaselib.c, lcorolib.c, ldebug.c). */
#define LUA_CORE
#define LUA_LIB
#define ltable_c
#define lvm_c
#include "lua/lprefix.h"
#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <float.h>
#include <limits.h>
#include <locale.h>
#include <math.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "lua/luaconf.h"
#undef LUAI_FUNC
#undef LUAI_DDEC
#undef LUAI_DDEF
#define LUAI_FUNC static
#define LUAI_DDEC(def)
#define LUAI_DDEF static
#include "lua/lua.h"
#include "lua/lauxlib.h"
extern int cw_lua_fuel;
int cw_lua_fuel = 0;                     /* how many thousand more steps the mod that is running may take */
static void cw_lua_step(lua_State *L) { static int n; if (++n < 200) return; n = 0; if (--cw_lua_fuel < 0) luaL_error(L, "took too long"); }

#include "lua/lzio.c"
#include "lua/lctype.c"
#include "lua/lopcodes.c"
#include "lua/lmem.c"
#include "lua/lundump.c"
#include "lua/ldump.c"
#include "lua/lstate.c"
#include "lua/lgc.c"
#include "lua/llex.c"
#include "lua/lcode.c"
#include "lua/lparser.c"
#include "lua/ldebug.c"
#include "lua/lfunc.c"
#include "lua/lobject.c"
#include "lua/ltm.c"
#include "lua/lstring.c"
#include "lua/ltable.c"
#include "lua/ldo.c"
#include "lua/lvm.c"
#include "lua/lapi.c"
#include "lua/lauxlib.c"
#include "lua/lbaselib.c"
#include "lua/lcorolib.c"
#include "lua/lmathlib.c"
#include "lua/lstrlib.c"
#include "lua/ltablib.c"
#include "lua/lutf8lib.c"
