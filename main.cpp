// Yarns Menu - native IL2CPP VR menu (arm64 Android / Quest)
// Speed Boost, Pull Mod, Predictions, PSA banner. Hidden at start, A button toggles.
#include <dlfcn.h>
#include <pthread.h>
#include <unistd.h>
#include <android/log.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "YarnsMenu", __VA_ARGS__)
extern "C" void* A64HookFunction(void* symbol, void* replace, void** result); static int DobbyHook(void* a, void* b, void** c) { A64HookFunction(a, b, c); return 0; } //
// ===================== GAME-SPECIFIC NAMES (edit to match your game) =====================
static const char* HOOK_CLASS   = "GorillaLocomotion.Player";   // class with a per-frame method
static const char* HOOK_METHOD  = "Update";
static const char* PLAYER_CLASS = "GorillaLocomotion.Player";
static const char* SPEED_FIELDS[] = {"maxJumpSpeed", "jumpMultiplier"};   // float fields
static const char* RB_FIELD     = "playerRigidBody";
static const char* RHAND_FIELD  = "rightHandTransform";
static const char* LHAND_FIELD  = "leftHandTransform";
static const char* RIG_CLASS    = "VRRig";                      // other players
static const char* POLLER_CLASS = "ControllerInputPoller";      // static 'instance' with button fields
static const char* PSA_TEXT     = "Welcome to the lobby!";
// =========================================================================================

typedef void* Obj;
struct V3 { float x, y, z; };
struct Q4 { float x, y, z, w; };
struct Col { float r, g, b, a; };
static V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
static V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static float vlen(V3 a) { return std::sqrt(dot(a, a)); }
static V3 norm(V3 a) { float l = vlen(a); return l > 1e-6f ? a * (1.f / l) : V3{0, 0, 0}; }
static V3 rotv(Q4 q, V3 v) { V3 u{q.x, q.y, q.z}; V3 t = cross(u, v) * 2.f; return v + t * q.w + cross(u, t); }
static Q4 conj(Q4 q) { return {-q.x, -q.y, -q.z, q.w}; }
static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

// ---------------------------------------------------------------- il2cpp api
static void* (*il2cpp_domain_get)();
static void** (*il2cpp_domain_get_assemblies)(void*, size_t*);
static void* (*il2cpp_assembly_get_image)(void*);
static void* (*il2cpp_class_from_name)(void*, const char*, const char*);
static void* (*il2cpp_class_get_parent)(void*);
static void* (*il2cpp_class_get_methods)(void*, void**);
static void* (*il2cpp_class_get_field_from_name)(void*, const char*);
static const char* (*il2cpp_method_get_name)(void*);
static uint32_t (*il2cpp_method_get_param_count)(void*);
static void* (*il2cpp_method_get_param)(void*, uint32_t);
static char* (*il2cpp_type_get_name)(void*);
static void (*il2cpp_field_get_value)(Obj, void*, void*);
static void (*il2cpp_field_set_value)(Obj, void*, void*);
static void (*il2cpp_field_static_get_value)(void*, void*);
static Obj (*il2cpp_runtime_invoke)(void*, Obj, void**, void**);
static Obj (*il2cpp_string_new)(const char*);
static void* (*il2cpp_object_unbox)(Obj);
static Obj (*il2cpp_object_new)(void*);
static void* (*il2cpp_thread_attach)(void*);
static void* (*il2cpp_class_get_type)(void*);
static Obj (*il2cpp_type_get_object)(void*);
static uint32_t (*il2cpp_gchandle_new)(Obj, int);
static void (*il2cpp_gchandle_free)(uint32_t);

static bool ResolveApi(void* h) {
#define RES(n) n = (decltype(n))dlsym(h, #n); if (!n) { LOG("missing " #n); return false; }
    RES(il2cpp_domain_get) RES(il2cpp_domain_get_assemblies) RES(il2cpp_assembly_get_image)
    RES(il2cpp_class_from_name) RES(il2cpp_class_get_parent) RES(il2cpp_class_get_methods)
    RES(il2cpp_class_get_field_from_name) RES(il2cpp_method_get_name) RES(il2cpp_method_get_param_count)
    RES(il2cpp_method_get_param) RES(il2cpp_type_get_name) RES(il2cpp_field_get_value)
    RES(il2cpp_field_set_value) RES(il2cpp_field_static_get_value) RES(il2cpp_runtime_invoke)
    RES(il2cpp_string_new) RES(il2cpp_object_unbox) RES(il2cpp_object_new) RES(il2cpp_thread_attach)
    RES(il2cpp_class_get_type) RES(il2cpp_type_get_object) RES(il2cpp_gchandle_new) RES(il2cpp_gchandle_free)
#undef RES
    return true;
}

// ---------------------------------------------------------------- lookup helpers
static std::map<std::string, void*> g_cls, g_mth, g_fld;

static void* K(const std::string& full) {
    auto it = g_cls.find(full);
    if (it != g_cls.end()) return it->second;
    std::string ns, nm = full;
    size_t p = full.rfind('.');
    if (p != std::string::npos) { ns = full.substr(0, p); nm = full.substr(p + 1); }
    size_t n = 0;
    void** as = il2cpp_domain_get_assemblies(il2cpp_domain_get(), &n);
    for (size_t i = 0; i < n; i++) {
        void* k = il2cpp_class_from_name(il2cpp_assembly_get_image(as[i]), ns.c_str(), nm.c_str());
        if (k) { g_cls[full] = k; return k; }
    }
    return nullptr;
}

static void* FindM(const char* cls, const char* name, int argc, const char* hint) {
    std::string key = std::string(cls) + "::" + name + "/" + std::to_string(argc) + (hint ? hint : "");
    auto it = g_mth.find(key);
    if (it != g_mth.end()) return it->second;
    for (void* c = K(cls); c; c = il2cpp_class_get_parent(c)) {
        void* iter = nullptr;
        while (void* m = il2cpp_class_get_methods(c, &iter)) {
            if (strcmp(il2cpp_method_get_name(m), name) != 0) continue;
            if ((int)il2cpp_method_get_param_count(m) != argc) continue;
            if (hint && argc > 0 && !strstr(il2cpp_type_get_name(il2cpp_method_get_param(m, 0)), hint)) continue;
            g_mth[key] = m;
            return m;
        }
    }
    return nullptr;
}

static void* FindF(const char* cls, const char* name) {
    std::string key = std::string(cls) + "." + name;
    auto it = g_fld.find(key);
    if (it != g_fld.end()) return it->second;
    for (void* c = K(cls); c; c = il2cpp_class_get_parent(c)) {
        void* f = il2cpp_class_get_field_from_name(c, name);
        if (f) { g_fld[key] = f; return f; }
    }
    return nullptr;
}

static Obj Call(const char* cls, const char* name, Obj self, std::vector<void*> args = {}, const char* hint = nullptr) {
    void* m = FindM(cls, name, (int)args.size(), hint);
    if (!m) { LOG("missing method %s::%s", cls, name); return nullptr; }
    void* exc = nullptr;
    Obj r = il2cpp_runtime_invoke(m, self, args.empty() ? nullptr : args.data(), &exc);
    if (exc) LOG("exception in %s::%s", cls, name);
    return r;
}

template <class T> static T Unbox(Obj o) { T t{}; if (o) memcpy(&t, il2cpp_object_unbox(o), sizeof(T)); return t; }

static bool FGet(Obj o, const char* cls, const char* f, void* out) {
    void* fi = FindF(cls, f);
    if (!fi || !o) return false;
    il2cpp_field_get_value(o, fi, out);
    return true;
}
static bool FSet(Obj o, const char* cls, const char* f, void* v) {
    void* fi = FindF(cls, f);
    if (!fi || !o) return false;
    il2cpp_field_set_value(o, fi, v);
    return true;
}
static Obj FObj(Obj o, const char* cls, const char* f) { Obj r = nullptr; FGet(o, cls, f, &r); return r; }
static Obj FStatic(const char* cls, const char* f) {
    Obj r = nullptr; void* fi = FindF(cls, f);
    if (fi) il2cpp_field_static_get_value(fi, &r);
    return r;
}

static Obj Keep(Obj o) { if (o) il2cpp_gchandle_new(o, 0); return o; } // stop the GC freeing it
static Obj Str(const char* s) { return il2cpp_string_new(s); }
static Obj TypeObj(const char* cls) { void* k = K(cls); return k ? il2cpp_type_get_object(il2cpp_class_get_type(k)) : nullptr; }

// ---------------------------------------------------------------- unity wrappers
static Obj TfOf(Obj comp) { return Call("UnityEngine.Component", "get_transform", comp); }
static V3 GetPos(Obj tf) { return Unbox<V3>(Call("UnityEngine.Transform", "get_position", tf)); }
static Q4 GetRot(Obj tf) { return Unbox<Q4>(Call("UnityEngine.Transform", "get_rotation", tf)); }
static void SetPos(Obj tf, V3 v) { Call("UnityEngine.Transform", "set_position", tf, {&v}); }
static void SetRot(Obj tf, Q4 q) { Call("UnityEngine.Transform", "set_rotation", tf, {&q}); }
static void SetLPos(Obj tf, V3 v) { Call("UnityEngine.Transform", "set_localPosition", tf, {&v}); }
static void SetLScale(Obj tf, V3 v) { Call("UnityEngine.Transform", "set_localScale", tf, {&v}); }
static void SetParent(Obj tf, Obj parent, bool keepWorld) { Call("UnityEngine.Transform", "SetParent", tf, {parent, &keepWorld}); }
static void SetActive(Obj go, bool a) { Call("UnityEngine.GameObject", "SetActive", go, {&a}); }
static Q4 LookRot(V3 fwd) { V3 up{0, 1, 0}; return Unbox<Q4>(Call("UnityEngine.Quaternion", "LookRotation", nullptr, {&fwd, &up})); }
static float TimeNow() { return Unbox<float>(Call("UnityEngine.Time", "get_time", nullptr)); }
static float DeltaTime() { return Unbox<float>(Call("UnityEngine.Time", "get_deltaTime", nullptr)); }
static Obj CamTf() {
    Obj cam = Call("UnityEngine.Camera", "get_main", nullptr);
    return cam ? TfOf(cam) : nullptr;
}

static Obj g_font, g_shader, g_colliderType, g_rendererType, g_textMeshType;

static bool InitAssets() {
    if (g_font) return true;
    g_colliderType = Keep(TypeObj("UnityEngine.Collider"));
    g_rendererType = Keep(TypeObj("UnityEngine.Renderer"));
    g_textMeshType = Keep(TypeObj("UnityEngine.TextMesh"));
    g_shader = Keep(Call("UnityEngine.Shader", "Find", nullptr, {Str("Sprites/Default")}));
    Obj fontType = TypeObj("UnityEngine.Font");
    Obj f = Call("UnityEngine.Resources", "GetBuiltinResource", nullptr, {fontType, Str("Arial.ttf")});
    if (!f) f = Call("UnityEngine.Resources", "GetBuiltinResource", nullptr, {fontType, Str("LegacyRuntime.ttf")});
    g_font = Keep(f);
    return g_font && g_shader && g_colliderType && g_rendererType && g_textMeshType;
}

static Obj MakeMat(Col c) {
    Obj m = il2cpp_object_new(K("UnityEngine.Material"));
    Call("UnityEngine.Material", ".ctor", m, {g_shader}, "UnityEngine.Shader");
    Call("UnityEngine.Material", "set_color", m, {&c});
    return Keep(m);
}

struct Part { Obj go, tf, mat; };

static Part MakePrim(int type, Obj parentTf, V3 lp, V3 ls, Col c) {
    Part p{};
    p.go = Keep(Call("UnityEngine.GameObject", "CreatePrimitive", nullptr, {&type}));
    Obj col = Call("UnityEngine.GameObject", "GetComponent", p.go, {g_colliderType}, "System.Type");
    if (col) Call("UnityEngine.Object", "DestroyImmediate", nullptr, {col}); // menu must not collide with the player
    p.tf = Keep(Call("UnityEngine.GameObject", "get_transform", p.go));
    if (parentTf) SetParent(p.tf, parentTf, false);
    SetLPos(p.tf, lp);
    SetLScale(p.tf, ls);
    Obj rend = Call("UnityEngine.GameObject", "GetComponent", p.go, {g_rendererType}, "System.Type");
    p.mat = MakeMat(c);
    Call("UnityEngine.Renderer", "set_sharedMaterial", rend, {p.mat});
    return p;
}

static Obj MakeText(Obj parentTf, const char* s, V3 lp, float cs, Col c, Obj* goOut = nullptr) {
    Obj go = il2cpp_object_new(K("UnityEngine.GameObject"));
    Call("UnityEngine.GameObject", ".ctor", go, {Str("t")});
    Keep(go);
    Obj tm = Keep(Call("UnityEngine.GameObject", "AddComponent", go, {g_textMeshType}));
    int fs = 64, anchor = 4, align = 1;
    Call("UnityEngine.TextMesh", "set_text", tm, {Str(s)});
    Call("UnityEngine.TextMesh", "set_font", tm, {g_font});
    Call("UnityEngine.TextMesh", "set_fontSize", tm, {&fs});
    Call("UnityEngine.TextMesh", "set_characterSize", tm, {&cs});
    Call("UnityEngine.TextMesh", "set_anchor", tm, {&anchor});
    Call("UnityEngine.TextMesh", "set_alignment", tm, {&align});
    Call("UnityEngine.TextMesh", "set_color", tm, {&c});
    Obj rend = Call("UnityEngine.GameObject", "GetComponent", go, {g_rendererType}, "System.Type");
    Call("UnityEngine.Renderer", "set_sharedMaterial", rend, {Call("UnityEngine.Font", "get_material", g_font)});
    Obj tf = Keep(Call("UnityEngine.GameObject", "get_transform", go));
    if (parentTf) SetParent(tf, parentTf, false);
    SetLPos(tf, lp);
    if (goOut) *goOut = go;
    return tm;
}

// ---------------------------------------------------------------- state
static bool g_open, g_speedOn, g_pullOn, g_predOn, g_psaOn;
static float g_speedMult = 1.5f, g_pullStr = 8.f, g_predTime = 0.25f, g_psaUntil;
static Obj g_player;
static std::map<std::string, float> g_origSpeed;

static void RestoreSpeed() {
    for (auto& kv : g_origSpeed) FSet(g_player, PLAYER_CLASS, kv.first.c_str(), &kv.second);
    g_origSpeed.clear();
}

static void ApplySpeed() {
    for (const char* f : SPEED_FIELDS) {
        if (!g_origSpeed.count(f)) { float v = 0; if (!FGet(g_player, PLAYER_CLASS, f, &v)) continue; g_origSpeed[f] = v; }
        float nv = g_origSpeed[f] * g_speedMult;
        FSet(g_player, PLAYER_CLASS, f, &nv);
    }
}

static void DoPull(Obj lh, Obj rh, bool gl, bool gr) {
    Obj rb = FObj(g_player, PLAYER_CLASS, RB_FIELD);
    if (!rb) return;
    V3 push{0, 0, 0};
    if (gl && lh) push = push + rotv(GetRot(lh), V3{0, 0, 1});
    if (gr && rh) push = push + rotv(GetRot(rh), V3{0, 0, 1});
    if (vlen(push) < 1e-4f) return;
    V3 v = Unbox<V3>(Call("UnityEngine.Rigidbody", "get_velocity", rb));
    v = v + norm(push) * (g_pullStr * DeltaTime());
    Call("UnityEngine.Rigidbody", "set_velocity", rb, {&v});
}

// ---------------------------------------------------------------- predictions
static std::vector<Obj> g_rigs;
static std::vector<uint32_t> g_rigH;
static std::map<Obj, V3> g_last, g_vel;
static std::vector<Part> g_markers;
static float g_nextScan;

static void ScanRigs() {
    for (auto h : g_rigH) il2cpp_gchandle_free(h);
    g_rigH.clear(); g_rigs.clear();
    Obj arr = Call("UnityEngine.Object", "FindObjectsOfType", nullptr, {TypeObj(RIG_CLASS)}, "System.Type");
    if (!arr) return;
    uint64_t n = *(uint64_t*)((char*)arr + 0x18);
    Obj* el = (Obj*)((char*)arr + 0x20);
    for (uint64_t i = 0; i < n && i < 64; i++) { g_rigs.push_back(el[i]); g_rigH.push_back(il2cpp_gchandle_new(el[i], 0)); }
}

static void HideMarkers(size_t from) {
    for (size_t i = from; i < g_markers.size(); i++) SetActive(g_markers[i].go, false);
}

static void Predictions(Obj camTf) {
    if (!g_predOn) { HideMarkers(0); return; }
    float now = TimeNow();
    if (now > g_nextScan) { g_nextScan = now + 0.5f; ScanRigs(); }
    float dt = DeltaTime();
    V3 head = camTf ? GetPos(camTf) : V3{0, 0, 0};
    size_t n = 0;
    for (Obj r : g_rigs) {
        if (!Unbox<bool>(Call("UnityEngine.Object", "op_Implicit", nullptr, {r}))) continue; // destroyed
        V3 p = GetPos(TfOf(r));
        auto it = g_last.find(r);
        if (it != g_last.end() && dt > 1e-4f) {
            V3 v = (p - it->second) * (1.f / dt);
            g_vel[r] = g_vel[r] * 0.7f + v * 0.3f;
        }
        g_last[r] = p;
        if (vlen(p - head) < 0.6f) continue; // skip yourself
        if (n >= g_markers.size()) g_markers.push_back(MakePrim(0, nullptr, V3{0, 0, 0}, V3{0.12f, 0.12f, 0.12f}, Col{1, 0.2f, 0.2f, 0.9f}));
        SetActive(g_markers[n].go, true);
        SetPos(g_markers[n].tf, p + g_vel[r] * g_predTime);
        n++;
    }
    HideMarkers(n);
}

// ---------------------------------------------------------------- PSA banner
static Obj g_bannerGo, g_bannerTf;

static void Banner(Obj camTf) {
    bool show = g_psaOn && TimeNow() < g_psaUntil && camTf;
    if (!g_bannerGo) {
        if (!show) return;
        MakeText(nullptr, PSA_TEXT, V3{0, 0, 0}, 0.01f, Col{1, 0.9f, 0.2f, 1}, &g_bannerGo);
        g_bannerTf = Keep(Call("UnityEngine.GameObject", "get_transform", g_bannerGo));
        SetParent(g_bannerTf, camTf, false);
        SetLPos(g_bannerTf, V3{0, 0.2f, 1.f});
    }
    SetActive(g_bannerGo, show);
}

// ---------------------------------------------------------------- menu
static const float PW = 0.62f, PH = 0.84f, TRACK = 0.5f;

struct Widget {
    float cx, cy, w, h;
    bool slider = false;
    float mn = 0, mx = 1;
    std::function<std::string()> text;
    std::function<bool()> isOn;
    std::function<void()> click;
    std::function<float()> get;
    std::function<void(float)> set;
    Obj tm = nullptr, mat = nullptr, handleTf = nullptr;
    std::string last;
    int lastCol = -1;
};

static std::vector<Widget> g_w;
static Obj g_rootGo, g_rootTf;
static Part g_laser;
static bool g_built;
static int g_active = -1;
static bool g_prevTrig;

static void AddButton(std::function<std::string()> text, float cx, float cy, float w, float h,
                      std::function<void()> click, std::function<bool()> isOn) {
    Widget wd; wd.cx = cx; wd.cy = cy; wd.w = w; wd.h = h; wd.text = text; wd.click = click; wd.isOn = isOn;
    Part bg = MakePrim(5, g_rootTf, V3{cx, cy, -0.005f}, V3{w, h, 1}, Col{0.25f, 0.25f, 0.3f, 1});
    wd.mat = bg.mat;
    wd.tm = MakeText(g_rootTf, text().c_str(), V3{cx, cy, -0.012f}, 0.0045f, Col{1, 1, 1, 1});
    g_w.push_back(wd);
}

static void AddToggle(const char* name, float y, bool* flag, std::function<void(bool)> onChange = nullptr) {
    std::string nm = name;
    AddButton([=]() { return nm + ": " + (*flag ? "ON" : "OFF"); }, 0, y, 0.54f, 0.06f,
              [=]() { *flag = !*flag; if (onChange) onChange(*flag); }, [=]() { return *flag; });
}

static void AddSlider(const char* name, float y, float mn, float mx, float* val) {
    std::string nm = name;
    Widget wd; wd.cx = 0; wd.cy = y; wd.w = 0.54f; wd.h = 0.08f; wd.slider = true; wd.mn = mn; wd.mx = mx;
    wd.get = [=]() { return *val; };
    wd.set = [=](float v) { *val = v; };
    wd.text = [=]() { char b[64]; snprintf(b, sizeof b, "%s: %.2f", nm.c_str(), *val); return std::string(b); };
    MakePrim(5, g_rootTf, V3{0, y - 0.02f, -0.004f}, V3{TRACK, 0.012f, 1}, Col{0.3f, 0.3f, 0.35f, 1});
    wd.handleTf = MakePrim(5, g_rootTf, V3{0, y - 0.02f, -0.008f}, V3{0.02f, 0.045f, 1}, Col{0.2f, 0.9f, 1, 1}).tf;
    wd.tm = MakeText(g_rootTf, wd.text().c_str(), V3{0, y + 0.02f, -0.012f}, 0.004f, Col{1, 1, 1, 1});
    g_w.push_back(wd);
}

static void BuildMenu() {
    g_rootGo = il2cpp_object_new(K("UnityEngine.GameObject"));
    Call("UnityEngine.GameObject", ".ctor", g_rootGo, {Str("YarnsMenu")});
    Keep(g_rootGo);
    g_rootTf = Keep(Call("UnityEngine.GameObject", "get_transform", g_rootGo));

    MakePrim(5, g_rootTf, V3{0, 0, 0}, V3{PW, PH, 1}, Col{0.07f, 0.07f, 0.1f, 0.96f});
    MakeText(g_rootTf, "Yarns Menu", V3{0, 0.37f, -0.012f}, 0.009f, Col{0.4f, 0.9f, 1, 1});

    AddToggle("Speed Boost", 0.27f, &g_speedOn, [](bool on) { if (!on) RestoreSpeed(); });
    AddSlider("Multiplier", 0.18f, 1.f, 3.f, &g_speedMult);
    AddToggle("Pull Mod", 0.07f, &g_pullOn);
    AddSlider("Strength", -0.02f, 1.f, 25.f, &g_pullStr);
    AddToggle("Predictions", -0.12f, &g_predOn);
    AddSlider("Lead time (s)", -0.21f, 0.f, 1.f, &g_predTime);
    AddButton([]() { return std::string("PSA: ") + (g_psaOn ? "ON" : "OFF"); }, -0.14f, -0.31f, 0.25f, 0.06f,
              []() { g_psaOn = !g_psaOn; }, []() { return g_psaOn; });
    AddButton([]() { return std::string("Show PSA"); }, 0.14f, -0.31f, 0.25f, 0.06f,
              []() { if (g_psaOn) g_psaUntil = TimeNow() + 6.f; }, nullptr);

    g_laser = MakePrim(3, nullptr, V3{0, 0, 0}, V3{0.004f, 0.004f, 1}, Col{0.2f, 0.9f, 1, 1});
    g_built = true;
}

static void ToggleMenu(Obj camTf) {
    if (g_open) {
        g_open = false; g_active = -1;
        SetActive(g_rootGo, false); SetActive(g_laser.go, false);
        return;
    }
    if (!camTf) return;
    if (!g_built) BuildMenu();

    V3 fwd = rotv(GetRot(camTf), V3{0, 0, 1});
    fwd.y = 0;
    fwd = norm(fwd);
    if (vlen(fwd) < 0.1f) fwd = V3{0, 0, 1};

    SetParent(g_rootTf, nullptr, true);
    SetPos(g_rootTf, GetPos(camTf) + fwd * 0.8f + V3{0, -0.05f, 0});
    SetRot(g_rootTf, LookRot(fwd));
    Obj rig = Call("UnityEngine.Transform", "get_parent", camTf);
    if (rig) SetParent(g_rootTf, rig, true); // follow the player

    SetActive(g_rootGo, true);
    SetActive(g_laser.go, true);
    g_open = true;
}

static void UpdateMenu(Obj rh, bool trigDown) {
    if (!rh) return;
    V3 rp = GetPos(g_rootTf);
    Q4 rq = GetRot(g_rootTf);
    V3 hp = GetPos(rh);
    V3 dir = rotv(GetRot(rh), V3{0, 0, 1});
    V3 normal = rotv(rq, V3{0, 0, 1});

    V3 end = hp + dir * 2.f;
    int hover = -1;
    bool onPlane = false;
    V3 lp{0, 0, 0};
    float denom = dot(dir, normal);
    if (std::fabs(denom) > 1e-4f) {
        float d = dot(rp - hp, normal) / denom;
        if (d > 0 && d < 3.f) {
            V3 wp = hp + dir * d;
            lp = rotv(conj(rq), wp - rp);
            onPlane = true;
            if (std::fabs(lp.x) <= PW / 2 && std::fabs(lp.y) <= PH / 2) {
                end = wp;
                for (size_t i = 0; i < g_w.size(); i++)
                    if (std::fabs(lp.x - g_w[i].cx) <= g_w[i].w / 2 && std::fabs(lp.y - g_w[i].cy) <= g_w[i].h / 2) { hover = (int)i; break; }
            }
        }
    }

    if (trigDown && !g_prevTrig && hover >= 0) {
        if (g_w[hover].slider) g_active = hover;
        else g_w[hover].click();
    }
    if (!trigDown) g_active = -1;
    if (g_active >= 0 && onPlane) {
        Widget& s = g_w[g_active];
        float t = clampf((lp.x + TRACK / 2) / TRACK, 0.f, 1.f);
        s.set(s.mn + (s.mx - s.mn) * t);
    }
    g_prevTrig = trigDown;

    // laser
    V3 seg = end - hp;
    SetPos(g_laser.tf, hp + seg * 0.5f);
    SetRot(g_laser.tf, LookRot(norm(seg)));
    SetLScale(g_laser.tf, V3{0.004f, 0.004f, vlen(seg)});

    // refresh widgets
    for (size_t i = 0; i < g_w.size(); i++) {
        Widget& w = g_w[i];
        std::string t = w.text();
        if (t != w.last) { w.last = t; Call("UnityEngine.TextMesh", "set_text", w.tm, {Str(t.c_str())}); }
        if (w.slider) {
            float x = ((w.get() - w.mn) / (w.mx - w.mn)) * TRACK - TRACK / 2;
            SetLPos(w.handleTf, V3{x, w.cy - 0.02f, -0.008f});
        } else {
            int code = ((w.isOn && w.isOn()) ? 1 : 0) + ((int)i == hover ? 2 : 0);
            if (code != w.lastCol) {
                w.lastCol = code;
                Col c = (code & 1) ? Col{0.15f, 0.6f, 0.25f, 1} : Col{0.25f, 0.25f, 0.3f, 1};
                if (code & 2) { c.r += 0.2f; c.g += 0.2f; c.b += 0.2f; }
                Call("UnityEngine.Material", "set_color", w.mat, {&c});
            }
        }
    }
}

// ---------------------------------------------------------------- per-frame tick (runs on Unity's main thread)
static void Tick() {
    if (!InitAssets()) return;

    Obj poller = FStatic(POLLER_CLASS, "instance");
    bool a = false; float trig = 0, gripL = 0, gripR = 0;
    if (poller) {
        FGet(poller, POLLER_CLASS, "rightControllerPrimaryButton", &a);
        FGet(poller, POLLER_CLASS, "rightControllerIndexFloat", &trig);
        FGet(poller, POLLER_CLASS, "leftControllerGripFloat", &gripL);
        FGet(poller, POLLER_CLASS, "rightControllerGripFloat", &gripR);
    }

    Obj camTf = CamTf();
    static bool prevA = false;
    if (a && !prevA) ToggleMenu(camTf);   // A button toggles the menu (hidden on load)
    prevA = a;

    Obj rh = FObj(g_player, PLAYER_CLASS, RHAND_FIELD);
    Obj lh = FObj(g_player, PLAYER_CLASS, LHAND_FIELD);

    if (g_open) UpdateMenu(rh, trig > 0.5f);
    if (g_speedOn) ApplySpeed();
    if (g_pullOn) DoPull(lh, rh, gripL > 0.5f, gripR > 0.5f);
    Predictions(camTf);
    Banner(camTf);
}

// ---------------------------------------------------------------- hook + boot
static void (*orig_Update)(void*, void*);
static void hook_Update(void* self, void* mi) {
    orig_Update(self, mi);
    g_player = self;
    Tick();
}

static void* boot(void*) {
    void* h = nullptr;
    while (!(h = dlopen("libil2cpp.so", RTLD_NOW | RTLD_NOLOAD))) sleep(1);
    sleep(5); // let the runtime finish starting
    if (!ResolveApi(h)) return nullptr;
    void* dom = nullptr;
    while (!(dom = il2cpp_domain_get())) sleep(1);
    il2cpp_thread_attach(dom);

    void* mi = nullptr;
    while (!(mi = FindM(HOOK_CLASS, HOOK_METHOD, 0, nullptr))) sleep(2);
    void* fn = *(void**)mi; // MethodInfo::methodPointer is the first field
    int r = DobbyHook(fn, (void*)hook_Update, (void**)&orig_Update);
    LOG("hooked %s::%s -> %d", HOOK_CLASS, HOOK_METHOD, r);
    return nullptr;
}

__attribute__((constructor)) static void init() {
    pthread_t t;
    pthread_create(&t, nullptr, boot, nullptr);
}
