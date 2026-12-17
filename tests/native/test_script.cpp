#include <cassert>
#include <cstdio>
#include "Script.h"
struct H : ScriptHost {
    float p[3] = {0, 0, 0}; std::string out;
    bool get(int, int, float* v) override { for (int i = 0; i < 3; i++) v[i] = p[i]; return true; }
    void set(int, int, const float* v) override { for (int i = 0; i < 3; i++) p[i] = v[i]; }
    void log(const std::string& s) override { out += s + ";"; }
};
int main() {
    H h; float dt = 0.5f;
    ScriptVM a(&h, 1);
    assert(a.load("function Start() log('s') end function Update(dt) local x,y,z=getPosition() setPosition(x+dt,y,z) end function OnCollision(n) log(n) end"));
    a.call("Start", nullptr, nullptr); a.call("Update", &dt, nullptr); a.call("OnCollision", nullptr, "Wall");
    assert(h.p[0] == 0.5f && h.out == "s;Wall;");
    ScriptVM b(&h, 2); assert(!b.load("while true do end"));      // runaway script is stopped
    ScriptVM c(&h, 3); assert(c.load("assert(os == nil and io == nil and load == nil)"));
    ScriptVM d(&h, 4); assert(!d.load("syntax ("));
    std::puts("script tests passed");
}
