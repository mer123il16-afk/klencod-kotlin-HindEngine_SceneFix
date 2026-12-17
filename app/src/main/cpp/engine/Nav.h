#pragma once
// Grid A* (8 directions, no corner cutting). Dependency-free so it is unit-tested on a PC.
#include <vector>
#include <queue>
#include <cmath>
#include <algorithm>
namespace nav {
// Returns cell indices from the first step to the goal; empty if unreachable.
inline std::vector<int> findPath(const std::vector<char>& blocked, int w, int h, int start, int goal) {
    std::vector<int> path, from((size_t)(w * h), -1);
    std::vector<float> cost((size_t)(w * h), 1e30f);
    typedef std::pair<float, int> N;
    std::priority_queue<N, std::vector<N>, std::greater<N>> open;
    cost[start] = 0; open.push(N(0.f, start));
    while (!open.empty()) {
        int c = open.top().second; open.pop();
        if (c == goal) { for (int p = goal; p != start; p = from[p]) path.push_back(p); std::reverse(path.begin(), path.end()); break; }
        int x = c % w, y = c / w;
        for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
            int nx = x + dx, ny = y + dy;
            if ((!dx && !dy) || nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
            int n = ny * w + nx;
            if (blocked[n] && n != goal) continue;
            if (dx && dy && (blocked[y * w + nx] || blocked[ny * w + x])) continue;
            float g = cost[c] + (dx && dy ? 1.4142f : 1.f);
            if (g >= cost[n]) continue;
            cost[n] = g; from[n] = c;
            int ax = std::abs(nx - goal % w), ay = std::abs(ny - goal / w);
            open.push(N(g + std::max(ax, ay) + 0.4142f * std::min(ax, ay), n));
        }
    }
    return path;
}
// Line of sight on the grid (end cells excluded).
inline bool lineClear(const std::vector<char>& blocked, int w, int a, int b) {
    int x0 = a % w, y0 = a / w, dx = b % w - x0, dy = b / w - y0, n = std::max(std::abs(dx), std::abs(dy)) * 2;
    for (int i = 1; i < n; i++) {
        int c = (int)std::lround(y0 + dy * (float)i / n) * w + (int)std::lround(x0 + dx * (float)i / n);
        if (c != a && c != b && blocked[c]) return false;
    }
    return true;
}
}
