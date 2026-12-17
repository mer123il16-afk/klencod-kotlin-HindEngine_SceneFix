#pragma once
// HIND ENGINE - GameObject / Component model.
// Every GameObject owns a Transform (pos/rot/scl, local to its parent) plus any number of Components.
// Components describe themselves through visit(PropVisitor&): the same description drives the Inspector,
// scene saving/loading, prefabs and property editing, so adding a new component later needs no UI/JNI work.
#include <string>
#include <vector>
#include <memory>
#include "MathUtil.h"

struct PropVisitor {
    virtual ~PropVisitor() {}
    virtual void f(const char* key, float& v, float mn, float mx) = 0;
    virtual void b(const char* key, bool& v) = 0;
    virtual void e(const char* key, int& v, const char* options) = 0;   // comma separated option names
    virtual void c(const char* key, V3& v) = 0;                         // colour, 0..1
    virtual void v3(const char* key, V3& v) = 0;
    virtual void s(const char* key, std::string& v, bool readOnly) = 0;
};

enum CompType { CT_MESH = 0, CT_MODEL, CT_LIGHT, CT_BOX, CT_PLAYER, CT_RIGID, CT_ANIM, CT_AUDIO, CT_NPC, CT_SCRIPT, CT_CAMERA, CT_COUNT };
enum MeshKind { MK_CUBE = 0, MK_SPHERE, MK_PLANE, MK_CYLINDER, MK_CONE, MK_COUNT };
enum LightKind { LK_POINT = 0, LK_SPOT, LK_SUN };

struct Component {
    virtual ~Component() {}
    virtual int type() const = 0;
    virtual const char* name() const = 0;
    virtual void visit(PropVisitor& v) = 0;
    virtual std::unique_ptr<Component> clone() const = 0;
    virtual void onChanged(const std::string&) {}
};

// Draws one of the built-in primitives with a PBR material.
struct MeshRenderer : Component {
    int mesh = MK_CUBE;
    V3 color{0.75f, 0.75f, 0.75f};
    float metallic = 0.0f, roughness = 0.5f;
    bool castShadow = true;
    int type() const override { return CT_MESH; }
    const char* name() const override { return "MeshRenderer"; }
    void visit(PropVisitor& v) override;
    std::unique_ptr<Component> clone() const override { return std::unique_ptr<Component>(new MeshRenderer(*this)); }
};

// Draws an imported glTF/GLB asset. tint / metallic / roughness multiply the asset's own material.
struct ModelRenderer : Component {
    std::string asset;
    V3 tint{1, 1, 1};
    float metallic = 1.0f, roughness = 1.0f;
    bool castShadow = true;
    int type() const override { return CT_MODEL; }
    const char* name() const override { return "ModelRenderer"; }
    void visit(PropVisitor& v) override;
    std::unique_ptr<Component> clone() const override { return std::unique_ptr<Component>(new ModelRenderer(*this)); }
};

struct Light : Component {
    int kind = LK_POINT;
    V3 color{1, 1, 1};
    float intensity = 1.0f, range = 10.0f, angle = 35.0f;
    int type() const override { return CT_LIGHT; }
    const char* name() const override { return "Light"; }
    void visit(PropVisitor& v) override;
    std::unique_ptr<Component> clone() const override { return std::unique_ptr<Component>(new Light(*this)); }
};

// Solid box used by play mode. autoFit = take the bounds of the renderer on the same object.
struct BoxCollider : Component {
    bool enabled = true, autoFit = true, isTrigger = false;   // trigger: reports contact, blocks nothing
    V3 center{0, 0, 0}, size{1, 1, 1};
    int type() const override { return CT_BOX; }
    const char* name() const override { return "BoxCollider"; }
    void visit(PropVisitor& v) override;
    void onChanged(const std::string& key) override { if (key == "center" || key == "size") autoFit = false; }
    std::unique_ptr<Component> clone() const override { return std::unique_ptr<Component>(new BoxCollider(*this)); }
};

// Marks the object where the first-person player starts in Play mode and holds the character settings.
struct PlayerController : Component {
    float speed = 4.5f, jumpSpeed = 5.5f, gravity = 14.0f, eyeHeight = 1.65f, radius = 0.3f, height = 1.8f;
    int type() const override { return CT_PLAYER; }
    const char* name() const override { return "PlayerController"; }
    void visit(PropVisitor& v) override;
    std::unique_ptr<Component> clone() const override { return std::unique_ptr<Component>(new PlayerController(*this)); }
};

// Simple rigid body (play mode): gravity, drag, bounce, friction. Collides as an axis-aligned box (no rotation).
struct Rigidbody : Component {
    float mass = 1.0f, drag = 0.05f, bounciness = 0.3f, friction = 0.5f;
    bool useGravity = true, isKinematic = false;
    V3 vel;                                   // runtime only
    int type() const override { return CT_RIGID; }
    const char* name() const override { return "Rigidbody"; }
    void visit(PropVisitor& v) override;
    std::unique_ptr<Component> clone() const override { return std::unique_ptr<Component>(new Rigidbody(*this)); }
};

// Keyframe animation of the owner's local transform (position / rotation / scale), played in Play mode.
struct Animator : Component {
    struct Key { float t; V3 pos, rot, scl; };
    bool loop = true, pingPong = false, playOnStart = true;
    float speed = 1.0f;
    std::vector<Key> keys;                    // sorted by time
    float time = 0; int dir = 1; bool playing = false;   // runtime only
    int type() const override { return CT_ANIM; }
    const char* name() const override { return "Animator"; }
    void visit(PropVisitor& v) override;
    std::unique_ptr<Component> clone() const override { return std::unique_ptr<Component>(new Animator(*this)); }
    float duration() const { return keys.empty() ? 0.0f : keys.back().t; }
    void addKey(const Key& k);                // replaces a key at (almost) the same time
    void sample(float t, V3& pos, V3& rot, V3& scl) const;   // linear interpolation (rotation = euler degrees, lerped)
    std::string encode() const;
    void decode(const std::string& s);
};

// 3D sound emitter. The engine computes gain / stereo pan per frame; the Android side plays the clip.
struct AudioSource : Component {
    std::string clip;
    float volume = 1.0f, minDistance = 1.0f, maxDistance = 25.0f;
    bool loop = false, playOnStart = true, spatial = true;
    int type() const override { return CT_AUDIO; }
    const char* name() const override { return "AudioSource"; }
    void visit(PropVisitor& v) override;
    std::unique_ptr<Component> clone() const override { return std::unique_ptr<Component>(new AudioSource(*this)); }
};

// Enemy / companion brain: patrols around its start point and chases the player around colliders.
struct NpcAgent : Component {
    enum { IDLE, PATROL, CHASE, ATTACK, SEARCH };
    float speed = 2.5f, detectRange = 8.0f, stopDistance = 1.2f, patrolRadius = 3.0f, radius = 0.4f;
    float damage = 10.0f, attackInterval = 1.0f, cooldown = 0;
    int state = IDLE, point = 0; bool started = false; float repath = 0; V3 home, seen; std::vector<V3> path;   // runtime only
    int type() const override { return CT_NPC; }
    const char* name() const override { return "NpcAgent"; }
    void visit(PropVisitor& v) override {
        v.f("speed", speed, 0.1f, 20.0f); v.f("detectRange", detectRange, 0.0f, 50.0f);
        v.f("stopDistance", stopDistance, 0.0f, 10.0f); v.f("patrolRadius", patrolRadius, 0.0f, 12.0f);
        v.f("radius", radius, 0.1f, 3.0f);
        v.f("damage", damage, 0.0f, 1000.0f); v.f("attackInterval", attackInterval, 0.1f, 10.0f);
    }
    std::unique_ptr<Component> clone() const override { return std::unique_ptr<Component>(new NpcAgent(*this)); }
};

// Lua behaviour: Start(), Update(dt), OnCollision(otherName). The file lives in the project's Assets.
struct ScriptComponent : Component {
    std::string file = "script.lua";
    int type() const override { return CT_SCRIPT; }
    const char* name() const override { return "Script"; }
    void visit(PropVisitor& v) override { v.s("file", file, false); }
    std::unique_ptr<Component> clone() const override { return std::unique_ptr<Component>(new ScriptComponent(*this)); }
};

// Game camera for Play mode. Follows `target` (object name) or the player; with neither it stays on its object.
struct CameraComponent : Component {
    bool enabled = true; V3 offset{0, 3, 6}; float fov = 60.0f; std::string target;
    int type() const override { return CT_CAMERA; }
    const char* name() const override { return "Camera"; }
    void visit(PropVisitor& v) override {
        v.b("enabled", enabled); v.v3("offset", offset); v.f("fov", fov, 30.0f, 110.0f); v.s("target", target, false);
    }
    std::unique_ptr<Component> clone() const override { return std::unique_ptr<Component>(new CameraComponent(*this)); }
};

// Scene-wide look: sky, fog, exposure, ambient light and bloom. Saved in the scene file ("ENV" line).
struct Environment {
    V3 skyTop{0.12f, 0.28f, 0.65f}, skyBottom{0.55f, 0.65f, 0.78f};
    bool fog = false;
    float fogDensity = 0.018f;
    V3 fogColor{0.77f, 0.83f, 0.9f};
    float exposure = 1.0f, ambient = 0.9f;
    bool bloom = true;
    float bloomThreshold = 0.75f, bloomIntensity = 0.6f;
    void visit(PropVisitor& v);
};

std::unique_ptr<Component> makeComponent(const std::string& typeName);
const char* meshNames();   // "Cube,Sphere,..."

struct GameObject {
    int id = 0;
    std::string name, tag = "Untagged";
    int parent = 0;          // 0 = scene root
    bool active = true;
    V3 pos, rot, scl{1, 1, 1};   // local transform
    std::vector<std::unique_ptr<Component>> comps;

    GameObject() {}
    GameObject(GameObject&&) = default;
    GameObject& operator=(GameObject&&) = default;
    GameObject clone() const;

    Component* get(int type) const {
        for (auto& c : comps) if (c->type() == type) return c.get();
        return nullptr;
    }
    MeshRenderer* mesh() const { return static_cast<MeshRenderer*>(get(CT_MESH)); }
    ModelRenderer* model() const { return static_cast<ModelRenderer*>(get(CT_MODEL)); }
    Light* light() const { return static_cast<Light*>(get(CT_LIGHT)); }
    BoxCollider* box() const { return static_cast<BoxCollider*>(get(CT_BOX)); }
    PlayerController* player() const { return static_cast<PlayerController*>(get(CT_PLAYER)); }
    Rigidbody* rigid() const { return static_cast<Rigidbody*>(get(CT_RIGID)); }
    Animator* anim() const { return static_cast<Animator*>(get(CT_ANIM)); }
    AudioSource* audio() const { return static_cast<AudioSource*>(get(CT_AUDIO)); }
    template <class T> T* add(T* c) { comps.emplace_back(c); return c; }
};
