#include "Script.h"
extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}
namespace {
ScriptVM* vm(lua_State* L) { return static_cast<ScriptVM*>(lua_touserdata(L, lua_upvalueindex(1))); }
int getV(lua_State* L, int what, int id) {
    float v[3]; if (!vm(L)->host->get(id, what, v)) return 0;
    for (float x : v) lua_pushnumber(L, x);
    return 3;
}
// optional object id (from find) at argument n; without it the script's own object
int target(lua_State* L, int n) { return lua_type(L, n) == LUA_TNUMBER ? (int)luaL_checknumber(L, n) : vm(L)->self; }
int setV(lua_State* L, int what) {
    float v[3]; for (int i = 0; i < 3; i++) v[i] = (float)luaL_checknumber(L, i + 1);
    vm(L)->host->set(target(L, 4), what, v); return 0;
}
int getPos(lua_State* L) { return getV(L, 0, target(L, 1)); }
int setPos(lua_State* L) { return setV(L, 0); }
int getRot(lua_State* L) { return getV(L, 1, target(L, 1)); }
int setRot(lua_State* L) { return setV(L, 1); }
int getVel(lua_State* L) { return getV(L, 2, target(L, 1)); }
int setVel(lua_State* L) { return setV(L, 2); }
int getPlayer(lua_State* L) { return getV(L, 3, target(L, 1)); }
int getInput(lua_State* L) { return getV(L, 4, vm(L)->self); }
int find_(lua_State* L) {
    const int id = vm(L)->host->find(luaL_checklstring(L, 1, nullptr));
    if (id < 0) lua_pushnil(L); else lua_pushnumber(L, id);
    return 1;
}
int setActive(lua_State* L) {
    const float v[3] = {lua_toboolean(L, 1) ? 1.0f : 0.0f, 0, 0};
    vm(L)->host->set(target(L, 2), 5, v); return 0;
}
int spawn_(lua_State* L) {
    const int id = vm(L)->host->spawn((int)luaL_checknumber(L, 1));
    if (id < 0) lua_pushnil(L); else lua_pushnumber(L, id);
    return 1;
}
int destroy_(lua_State* L) { vm(L)->host->destroy(target(L, 1)); return 0; }
int logf_(lua_State* L) { vm(L)->host->log(luaL_checklstring(L, 1, nullptr)); return 0; }
void stop(lua_State* L, lua_Debug*) { luaL_error(L, "instruction limit (infinite loop?)"); }
}
ScriptVM::~ScriptVM() { if (L) lua_close(L); }
bool ScriptVM::run(int nargs) {
    lua_sethook(L, stop, LUA_MASKCOUNT, 200000);
    if (lua_pcall(L, nargs, 0, 0) == LUA_OK) return true;
    const char* m = lua_tolstring(L, -1, nullptr);
    host->log(std::string("Lua error: ") + (m ? m : "?"));
    lua_settop(L, 0); dead = true; return false;
}
bool ScriptVM::load(const std::string& code) {
    L = luaL_newstate(); if (!L) return false;
    const luaL_Reg libs[] = {{"_G", luaopen_base}, {"math", luaopen_math}, {"string", luaopen_string}, {"table", luaopen_table}};
    for (auto& l : libs) { luaL_requiref(L, l.name, l.func, 1); lua_settop(L, 0); }
    for (const char* n : {"dofile", "loadfile", "load"}) { lua_pushnil(L); lua_setglobal(L, n); }
    const luaL_Reg api[] = {{"getPosition", getPos}, {"setPosition", setPos}, {"getRotation", getRot}, {"setRotation", setRot},
        {"getVelocity", getVel}, {"setVelocity", setVel}, {"getPlayer", getPlayer}, {"getInput", getInput}, {"find", find_}, {"spawn", spawn_}, {"destroy", destroy_}, {"setActive", setActive}, {"log", logf_}};
    for (auto& f : api) { lua_pushlightuserdata(L, this); lua_pushcclosure(L, f.func, 1); lua_setglobal(L, f.name); }
    if (luaL_loadbufferx(L, code.data(), code.size(), "script", "t") != LUA_OK) {
        host->log(std::string("Lua error: ") + lua_tolstring(L, -1, nullptr)); dead = true; return false;
    }
    return run(0);
}
void ScriptVM::call(const char* fn, const float* num, const char* str) {
    if (!L || dead) return;
    if (lua_getglobal(L, fn) != LUA_TFUNCTION) { lua_settop(L, 0); return; }
    if (num) lua_pushnumber(L, *num);
    if (str) lua_pushstring(L, str);
    run(num || str ? 1 : 0);
}
