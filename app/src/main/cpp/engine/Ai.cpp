// HIND ENGINE - NPC state machine (Idle / Patrol / Chase) driven by grid navigation. Play mode only.
#include "Engine.h"
#include "Nav.h"
#include <fstream>
#include <sstream>

namespace {
struct Bridge : ScriptHost {
    Engine* e; V3 player;
    std::function<bool(int, int, float*)> g; std::function<void(int, int, const float*)> st;
    std::function<int(const char*)> fd;
    int find(const char* n) override { return fd(n); }
    int spawn(int id) override { return e->spawnCopy(id); }
    void destroy(int id) override { e->doomed.push_back(id); }
    bool get(int id, int what, float* v) override { return g(id, what, v); }
    void set(int id, int what, const float* v) override { st(id, what, v); }
    void log(const std::string& s) override { if (e->scriptLog.size() < 4000) e->scriptLog += s + "\n"; }
};
}

void Engine::startScripts() {
    scripts.clear(); contacts.clear(); touching.clear(); spawned.clear(); doomed.clear(); fixedAcc = 0;
    auto b = std::make_shared<Bridge>();
    b->e = this;
    b->g = [this](int id, int what, float* v) {
        GameObject* o = find(id); if (!o) return false;
        V3 r = what == 0 ? o->pos : what == 1 ? o->rot : what == 4 ? V3(mvx, mvy, jumpReq ? 1.0f : 0.0f) : ppos;
        if (what == 2) { if (!o->rigid()) return false; r = o->rigid()->vel; }
        v[0] = r.x; v[1] = r.y; v[2] = r.z; return true;
    };
    b->st = [this](int id, int what, const float* v) {
        GameObject* o = find(id); if (!o || !std::isfinite(v[0] + v[1] + v[2])) return;
        const V3 r(v[0], v[1], v[2]);
        if (what == 5) {                                       // show / hide, restored when Play stops
            activeBefore.emplace(id, o->active);
            o->active = v[0] > 0.5f; touch(); return;
        }
        bool saved = false;
        for (auto& s : playSnap) if (s.id == id) saved = true;
        if (!saved) playSnap.push_back({o->id, o->pos, o->rot, o->scl});
        if (what == 0) o->pos = r; else if (what == 1) o->rot = r; else if (what == 2 && o->rigid()) o->rigid()->vel = r;
        touch();
    };
    b->fd = [this](const char* n) { for (auto& o : objs) if (o.name == n) return (int)o.id; return -1; };
    scriptHost = b;
    for (auto& o : objs) {
        ScriptComponent* sc = static_cast<ScriptComponent*>(o.get(CT_SCRIPT));
        if (!sc) continue;
        playSnap.push_back({o.id, o.pos, o.rot, o.scl});
        std::ifstream f(assetRoot + "/" + sc->file);
        if (sc->file.find("..") != std::string::npos || !f) { b->log("Script not found: " + sc->file); continue; }
        std::stringstream code; code << f.rdbuf();
        auto vm = std::make_shared<ScriptVM>(b.get(), o.id);
        if (vm->load(code.str())) { vm->call("Start", nullptr, nullptr); scripts.push_back(vm); }
    }
}

void Engine::hurtPlayer(float amount) {
    health = std::max(0.0f, health - amount);
    if (health <= 0) {                                          // respawn where Play started
        deaths++; health = 100.0f; ppos = spawn; pvy = 0;
        scriptLog += "Player died - respawned\n";
        for (auto& o : objs)
            if (NpcAgent* n = static_cast<NpcAgent*>(o.get(CT_NPC))) { n->state = NpcAgent::PATROL; n->cooldown = n->attackInterval; n->path.clear(); }
    } else {
        scriptLog += "Player HP: " + std::to_string((int)health) + "\n";
    }
}

int Engine::spawnCopy(int id) {
    const GameObject* src = find(id);
    if (!src || spawned.size() >= 300) return -1;                // cap protects weak phones
    std::map<int, int> ids;
    const int nid = cloneSubtree(id, src->parent, ids);
    if (nid < 0) return -1;
    for (auto& p : ids) spawned.insert(p.second);
    find(nid)->active = true;
    touch();
    return nid;
}

// destroy(): spawned copies are removed; scene objects are only hidden so Stop brings them back.
void Engine::flushDoomed() {
    for (int id : doomed) {
        GameObject* o = find(id);
        if (!o) continue;
        if (spawned.count(id)) {
            const int keep = sel; sel = id; removeSelected(); sel = keep;
            spawned.erase(id);
        } else {
            activeBefore.emplace(id, o->active);
            o->active = false;
        }
        touch();
    }
    doomed.clear();
}

void Engine::updateScripts(float dt) {
    const float step = 1.0f / 60.0f;
    fixedAcc = std::min(fixedAcc + dt, 5 * step);               // never spiral on slow phones
    for (; fixedAcc >= step; fixedAcc -= step)
        for (auto& vm : scripts) vm->call("FixedUpdate", &step, nullptr);
    for (auto& vm : scripts) vm->call("Update", &dt, nullptr);
    for (auto it = touching.begin(); it != touching.end();) {
        if ((it->second += dt) > 0.1f) it = touching.erase(it); else ++it;
    }
    std::set<std::pair<int, int>> now(contacts.begin(), contacts.end());
    contacts.clear();
    for (auto& c : now) {
        const bool fresh = !touching.count(c);
        touching[c] = 0;
        if (!fresh) continue;                                   // report only new contacts
        for (auto& vm : scripts) {
            const int other = vm->self == c.first ? c.second : vm->self == c.second ? c.first : -1;
            if (other == -1) continue;
            GameObject* o = other == -2 ? nullptr : find(other);
            if (o || other == -2) vm->call("OnCollision", nullptr, o ? o->name.c_str() : "Player");
        }
    }
    flushDoomed();
}

// Objects tagged "Door" slide up while the player or an NPC is near, and close again afterwards.
void Engine::updateDoors() {
    for (size_t i = 0; i < objs.size(); i++) {
        if (!live[i] || objs[i].tag != "Door") continue;
        ensureWorld();
        V3 c, e;
        if (!colliderBox(i, c, e)) continue;
        const int id = objs[i].id;
        auto it = doors.find(id);
        const V3 base = it != doors.end() ? it->second : mtrans(world[i]);
        const V3 shut = c + (base - mtrans(world[i]));
        auto near = [&](const V3& p) { return std::fabs(p.x - shut.x) < e.x + 1.5f && std::fabs(p.z - shut.z) < e.z + 1.5f; };
        bool open = near(ppos);
        for (size_t k = 0; k < objs.size() && !open; k++)
            if (live[k] && objs[k].get(CT_NPC) && near(mtrans(world[k]))) open = true;
        if (open && it == doors.end()) {
            doors[id] = base;
            playSnap.push_back({id, objs[i].pos, objs[i].rot, objs[i].scl});
            setWorldPos(i, base + V3(0, std::max(e.y * 2, 2.2f) + 0.2f, 0));   // clear of the player's head
        } else if (!open && it != doors.end()) {
            setWorldPos(i, base);
            doors.erase(it);
        }
    }
}

void Engine::startCamera() {
    camId = -1;
    ensureWorld();
    for (size_t i = 0; i < objs.size(); i++) {
        const CameraComponent* c = static_cast<const CameraComponent*>(objs[i].get(CT_CAMERA));
        if (live[i] && c && c->enabled) { camId = objs[i].id; editorFov = fov; fov = c->fov; break; }
    }
    const int pi = camId >= 0 && pObjId >= 0 ? indexOf(pObjId) : -1;
    if (pi < 0) return;
    playSnap.push_back({pObjId, objs[(size_t)pi].pos, objs[(size_t)pi].rot, objs[(size_t)pi].scl});
    V3 c, e;                                   // keep the model's height above the feet
    pFeet = colliderBox((size_t)pi, c, e) ? mtrans(world[(size_t)pi]).y - (c.y - e.y) : 0.0f;
    ppos.y -= pFeet;
    spawn = ppos;
}

void Engine::gameCamera(V3& eye, V3& f) const {
    const int ci = camId >= 0 ? indexOf(camId) : -1;
    if (ci < 0) return;
    const CameraComponent* cam = static_cast<const CameraComponent*>(objs[(size_t)ci].get(CT_CAMERA));
    if (!cam) return;
    ensureWorld();
    V3 focus = ppos; float yaw = -pyaw;
    bool follow = pObjId >= 0;
    if (!cam->target.empty()) {
        follow = false;
        for (size_t i = 0; i < objs.size(); i++)
            if (objs[i].name == cam->target) { focus = mtrans(world[i]); yaw = objs[i].rot.y; follow = true; break; }
    }
    if (!follow) { eye = mtrans(world[(size_t)ci]); f = vnorm(xformDir(world[(size_t)ci], V3(0, 0, -1))); return; }
    const float s = std::sin(yaw * kDeg), co = std::cos(yaw * kDeg);
    const V3 o = cam->offset;
    eye = focus + V3(o.x * co + o.z * s, o.y, -o.x * s + o.z * co);
    f = vnorm(focus + V3(0, 1, 0) - eye);
}

// Ready-made objects for the Create menu.
int Engine::addPreset(int kind, const std::string& name) {
    const int id = addObject(kind == 2 ? T_SPHERE : kind == 3 ? T_EMPTY : T_CUBE, name);
    GameObject* o = find(id);
    if (!o) return id;
    MeshRenderer* m = o->mesh();
    if (kind == 0) {
        o->scl = V3(0.7f, 1.4f, 0.7f); o->pos.y = 0.7f; if (m) m->color = V3(0.85f, 0.2f, 0.15f);
        o->add(new NpcAgent());
    } else if (kind == 1) {
        o->scl = V3(3.0f, 2.5f, 0.3f); o->pos.y = 1.25f; o->tag = "Door"; if (m) m->color = V3(0.45f, 0.28f, 0.14f);
    } else if (kind == 2) {
        o->scl = V3(0.6f, 0.6f, 0.6f); if (m) { m->color = V3(1.0f, 0.78f, 0.1f); m->metallic = 0.9f; }
        if (BoxCollider* b = static_cast<BoxCollider*>(o->get(CT_BOX))) b->isTrigger = true;
        ScriptComponent* s = new ScriptComponent(); s->file = "coin.lua"; o->add(s);
        const std::string path = assetRoot + "/coin.lua";
        if (!assetRoot.empty() && !std::ifstream(path)) {
            std::ofstream f(path);
            f << "function OnCollision(name)\n  if name == 'Player' then\n    log('Player got a coin')\n    setActive(false)\n  end\nend\n";
        }
    } else if (kind == 3) {
        o->add(new CameraComponent());
    } else {
        o->pos.y = 4.0f; o->add(new Rigidbody());
    }
    touch();
    return id;
}

void Engine::updateNpcs(float dt) {
    const int W = 128;
    
    for (size_t i = 0; i < objs.size(); i++) {
        if (!live[i]) continue;
        NpcAgent* a = static_cast<NpcAgent*>(objs[i].get(CT_NPC));
        if (!a) continue;
        ensureWorld();
        const V3 p = mtrans(world[i]);
        if (!a->started) { a->home = p; a->started = true; }
        const float px = ppos.x - p.x, pz = ppos.z - p.z;
        const float dist = std::sqrt(px * px + pz * pz);
        const int old = a->state;
        // 64 m window at 0.5 m cells; 128 m at 1 m cells when the player or patrol is farther away
        const float cell = dist > 28.0f && dist <= a->detectRange * 1.3f ? 1.0f : 0.5f;
        const float x0 = p.x - W * cell / 2, z0 = p.z - W * cell / 2;
        auto cellOf = [&](float v, float o) { return std::min(W - 1, std::max(0, (int)std::floor((v - o) / cell))); };
        std::vector<char> blocked(W * W, 0), opaque(W * W, 0);   // blocked = walls grown by NPC radius
        for (size_t j = 0; j < objs.size(); j++) {
            if (j == i || !live[j] || objs[j].id == pObjId || objs[j].get(CT_NPC)) continue;
            V3 c, e;
            if (isTrigger(j) || !colliderBox(j, c, e)) continue;
            if (c.y + e.y <= p.y - 0.3f || c.y - e.y >= p.y + 1.0f) continue;   // floor or overhead
            {   // sight uses the real footprint: cells whose centre is covered (thin walls keep one row)
                int ax = cellOf(c.x - e.x + cell / 2, x0), bx = cellOf(c.x + e.x - cell / 2, x0);
                int ay = cellOf(c.z - e.z + cell / 2, z0), by = cellOf(c.z + e.z - cell / 2, z0);
                if (bx < ax) ax = bx = cellOf(c.x, x0);
                if (by < ay) ay = by = cellOf(c.z, z0);
                for (int y = ay; y <= by; y++)
                    for (int x = ax; x <= bx; x++) opaque[y * W + x] = 1;
            }
            if (objs[j].tag == "Door") continue;      // closed doors hide the player but stay walkable for paths
            const float mx = e.x + a->radius, mz = e.z + a->radius;
            if (c.x + mx < x0 || c.x - mx > x0 + W * cell || c.z + mz < z0 || c.z - mz > z0 + W * cell) continue;
            for (int y = cellOf(c.z - mz, z0); y <= cellOf(c.z + mz, z0); y++)
                for (int x = cellOf(c.x - mx, x0); x <= cellOf(c.x + mx, x0); x++) blocked[y * W + x] = 1;
        }
        const int s = cellOf(p.z, z0) * W + cellOf(p.x, x0);
        blocked[s] = 0;
        const bool sees = dist <= a->detectRange && nav::lineClear(opaque, W, s, cellOf(ppos.z, z0) * W + cellOf(ppos.x, x0));
        a->cooldown = std::max(0.0f, a->cooldown - dt);
        if (sees && dist <= a->stopDistance && std::fabs(ppos.y - p.y) < 2.0f && a->cooldown <= 0 && a->damage > 0) {
            a->cooldown = a->attackInterval;
            hurtPlayer(a->damage);
        }
        if (sees) { a->seen = ppos; a->state = dist <= a->stopDistance ? NpcAgent::ATTACK : NpcAgent::CHASE; }
        else if (a->state == NpcAgent::CHASE || a->state == NpcAgent::ATTACK) a->state = NpcAgent::SEARCH;
        else if (a->state == NpcAgent::SEARCH) { const float sx = a->seen.x - p.x, sz = a->seen.z - p.z; if (sx * sx + sz * sz < 1.0f) a->state = NpcAgent::PATROL; }
        else a->state = a->patrolRadius > 0 ? NpcAgent::PATROL : NpcAgent::IDLE;
        V3 sep = p;                                             // keep NPCs from overlapping
        for (size_t j = 0; j < objs.size(); j++) {
            NpcAgent* o = j != i && live[j] ? static_cast<NpcAgent*>(objs[j].get(CT_NPC)) : nullptr;
            if (!o) continue;
            const V3 q = mtrans(world[j]);
            const float dx = p.x - q.x, dz = p.z - q.z, d = std::sqrt(dx * dx + dz * dz), m = a->radius + o->radius;
            if (d > 1e-4f && d < m) {
                const float nx = sep.x + dx / d * (m - d) * 0.5f, nz = sep.z + dz / d * (m - d) * 0.5f;
                if (!blocked[cellOf(nz, z0) * W + cellOf(nx, x0)]) { sep.x = nx; sep.z = nz; }
            }
        }
        if (a->state == NpcAgent::IDLE || a->state == NpcAgent::ATTACK) { setWorldPos(i, sep); continue; }

        V3 goal = a->state == NpcAgent::SEARCH ? a->seen : ppos;
        if (a->state == NpcAgent::PATROL) {          // four points around the start position
            const float ox[4] = {1, 0, -1, 0}, oz[4] = {0, 1, 0, -1};
            goal = V3(a->home.x + ox[a->point] * a->patrolRadius, p.y, a->home.z + oz[a->point] * a->patrolRadius);
        }
        a->repath -= dt;
        if (a->repath <= 0 || old != a->state) {
            a->repath = 0.4f;
            int g = cellOf(goal.z, z0) * W + cellOf(goal.x, x0);
            if (blocked[g]) {       // target hugs a wall: head for the nearest free cell beside it
                float best = 1e9f; const int gx = g % W, gy = g / W; int found = g;
                for (int y = std::max(0, gy - 4); y <= std::min(W - 1, gy + 4); y++)
                    for (int x = std::max(0, gx - 4); x <= std::min(W - 1, gx + 4); x++) {
                        const float d = (float)((x - gx) * (x - gx) + (y - gy) * (y - gy));
                        if (!blocked[y * W + x] && d < best) { best = d; found = y * W + x; }
                    }
                g = found;
            }
            a->path.clear();
            for (int c : nav::findPath(blocked, W, W, s, g))
                a->path.push_back(V3(x0 + (c % W + 0.5f) * cell, p.y, z0 + (c / W + 0.5f) * cell));
            if (a->path.empty()) { if (a->state == NpcAgent::PATROL) a->point = (a->point + 1) % 4; else if (a->state == NpcAgent::SEARCH) a->state = NpcAgent::PATROL; }
        }
        V3 np = sep;
        float step = a->speed * dt;
        while (step > 0 && !a->path.empty()) {
            const float dx = a->path[0].x - np.x, dz = a->path[0].z - np.z, d = std::sqrt(dx * dx + dz * dz);
            if (d <= step) { np.x = a->path[0].x; np.z = a->path[0].z; step -= d; a->path.erase(a->path.begin()); }
            else { np.x += dx / d * step; np.z += dz / d * step; step = 0; }
        }
        if (a->state == NpcAgent::PATROL) {
            const float gx = goal.x - np.x, gz = goal.z - np.z;
            if (gx * gx + gz * gz < cell * cell) { a->point = (a->point + 1) % 4; a->repath = 0; }
        }
        setWorldPos(i, np);
    }
}
