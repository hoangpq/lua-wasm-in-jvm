#include <string.h>
#define lbrigde_c

#include <stdint.h>
#include <stdlib.h>

#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"

typedef enum {
  LUA_VAL_NIL = 0,
  LUA_VAL_INTEGER = 1,
  LUA_VAL_NUMBER = 2,
  LUA_VAL_BOOL = 3,
  LUA_VAL_STRING = 4, // returns ptr to string in wasm memory
} LuaValType;

// Pack type (high 32 bits) + value (low 32 bits) into i64
static inline int64_t pack(LuaValType type, int32_t value) {
  return ((int64_t)type << 32) | (uint32_t)value;
}

__attribute__((used)) __attribute__((export_name("alloc"))) uint8_t *
alloc(uint32_t len) {
  return (uint8_t *)malloc(len);
}

__attribute__((used)) __attribute__((export_name("dealloc"))) void
dealloc(uint32_t ptr) {
  free((void *)(uintptr_t)ptr);
}

__attribute__((export_name("lua_eval"))) uint32_t lua_eval(lua_State *L,
                                                           const char *code) {
  // Evaluate code
  int result = luaL_dostring(L, code);

  if (result != LUA_OK) {
    const char *s = lua_tostring(L, -1);
    size_t len = strlen(s) + 1;
    // copy string
    char *buf = (char *)malloc(len);
    memcpy(buf, s, len);

    lua_pop(L, 1);
    return (uint32_t)buf;
  }

  return (uint32_t)L;
}

__attribute__((export_name("lua_get"))) uint32_t lua_get(lua_State *L,
                                                         const char *key) {
  lua_getglobal(L, key); // Push 'a' onto the stack
  if (lua_isinteger(L, -1)) {
    // Check if it's an integer
    int value = lua_tointeger(L, -1);
    lua_pop(L, 1);
    return value;
  }

  lua_pop(L, 1);
  return -1;
}

__attribute__((export_name("lua_get_string"))) uint32_t
lua_get_string(lua_State *L, const char *key) {
  lua_getglobal(L, key); // Push 'a' onto the stack
  if (lua_isstring(L, -1)) {
    // Check if it's an string
    const char *s = lua_tostring(L, -1);
    size_t len = strlen(s) + 1;
    // copy string
    char *buf = (char *)malloc(len);
    memcpy(buf, s, len);

    lua_pop(L, 1);

    return (int32_t)(uintptr_t)buf;
  }

  lua_pop(L, 1);
  return -1;
}

// Declare the Kotlin function as a Wasm import
__attribute__((import_module("env"), import_name("jvm_add")))
extern int jvm_add(int a, int b);


// Expose it to Lua as a C function
static int lua_jvm_add(lua_State *L) {
  int a = luaL_checkinteger(L, 1);
  int b = luaL_checkinteger(L, 2);
  int result = jvm_add(a, b);  // calls Kotlin via Wasm import
  lua_pushinteger(L, result);
  return 1;
}

// Wasm import — send string pointer + length to Kotlin
__attribute__((import_module("env"), import_name("jvm_print")))
extern void jvm_print(const char *ptr, int len);


static int lua_print_override(lua_State *L) {
  int nargs = lua_gettop(L);
  luaL_Buffer buf;
  luaL_buffinit(L, &buf);

  for (int i = 1; i <= nargs; i++) {
    if (i > 1) luaL_addstring(&buf, "\t");

    size_t len;
    const char *s = luaL_tolstring(L, i, &len);  // any type → string
    luaL_addlstring(&buf, s, len);
    lua_pop(L, 1);  // pop luaL_tolstring result
  }

  // luaL_addstring(&buf, "\n");
  luaL_pushresult(&buf); // push final string

  size_t len;
  const char *result = lua_tolstring(L, -1, &len);
  jvm_print(result, (int)len); // forward to Kotlin
  lua_pop(L, 1);

  return 0;
}

__attribute__((export_name("lua_init"))) uint32_t lua_init() {
  lua_State *L = luaL_newstate();

  luaL_openlibs(L);
  lua_register(L, "jvm_add", lua_jvm_add);
  lua_register(L, "print", lua_print_override);

  return (uint32_t)L;
}
