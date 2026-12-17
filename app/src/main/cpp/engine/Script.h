#pragma once
// Sandboxed Lua 5.4 instance per scripted object. No engine/GL dependency.
#include <string>
extern "C" { struct lua_State; }
struct ScriptHost {
    virtual ~ScriptHost() {}
    virtual bool get(int id, int what, float* v) = 0;          // 0 position, 1 rotation, 2 velocity, 3 player
    virtual void set(int id, int what, const float* v) = 0;
    virtual void log(const std::string& s) = 0;
    virtual int find(const char*) { return -1; }               // object id by name
    virtual int spawn(int) { return -1; }                      // clone, returns new id
    virtual void destroy(int) {}
};
class ScriptVM {
public:
    ScriptVM(ScriptHost* h, int id) : host(h), self(id) {}
    ~ScriptVM();
    bool load(const std::string& code);
    void call(const char* fn, const float* num, const char* str);   // missing function = no-op
    ScriptHost* host; int self; bool dead = false;
private:
    bool run(int nargs);
    lua_State* L = nullptr;
};
