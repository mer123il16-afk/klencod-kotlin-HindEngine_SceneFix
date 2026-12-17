#include <cassert>
#include <cstdio>
#include "Nav.h"
int main() {
    const int W = 10;
    std::vector<char> g(W * W, 0);
    assert(nav::findPath(g, W, W, 0, 99).size() == 9);                 // straight diagonal
    for (int y = 0; y < 9; y++) g[y * W + 5] = 1;                      // wall with one gap
    auto p = nav::findPath(g, W, W, 0, 9);
    assert(!p.empty() && p.back() == 9);
    for (int c : p) assert(!g[c]);
    g[9 * W + 5] = 1;
    assert(nav::findPath(g, W, W, 0, 9).empty());                      // closed wall
    g[9 * W + 5] = 0;
    assert(!nav::lineClear(g, W, 0, 9));
    assert(nav::lineClear(g, W, 90, 99));
    std::puts("nav tests passed");
}
