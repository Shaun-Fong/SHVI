// cheats.asi - 统一的作弊菜单（F4 打开/关闭）。
//
// 只有一个菜单，根页面下三个子菜单：
//   玩家：生命、无敌、锁定生命、最大生命值、禁止布娃娃、通缉、位置、坐入最近载具、冻结位置
//   载具：已生成载具数量、【移除所有生成的载具】、生成选项、分类子菜单（超跑/跑车/肌肉车/
//         轿车/SUV/摩托/商用/飞机/船/特种），每个分类里直接回车生成；修复/清洗/解锁车门
//   摄像机：通用镜头参数（旋转灵敏度 / FOV / 关闭抖动 / 镜头平滑）在最上面；自由视角（脚本相机，WASD+鼠标）；
//         跟随视角（锁在角色身上，脚本相机绕角色公转，可调距离与焦点 X/Y/Z 偏移）
//
// 生成走游戏自己的载具创建脚本函数（program 0x48391B87，offset 0xFFFFFF01，
// 13 个参数，返回 1 个 Task）；这条路径是 shvi 在 1.0.2.1 上验证过的。
#include <shvi/shvi.hpp>
#include <shvi/ui.hpp>
#include <shvi/vi_ui.hpp>
#include <shvi/natives_full.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace {

namespace A = shvi::nativedb::all;
namespace ui = shvi::ui;
using shvi::nativedb::Vec3;

constexpr std::uint32_t kNativeModule = 0x48391B87;      // joaat("native")
constexpr std::uint32_t kCreateVehicleWrapper = 0xFFFFFF01;
constexpr int kMaxWorldVehicles = 512;
constexpr std::size_t kMaxTracked = 256;

struct VehicleEntry {
    const char* label;
    std::uint64_t key;
};

struct Category {
    const char* title;
    const VehicleEntry* vehicles;
    std::size_t count;
};

// 载具来自 nativedb 的 vehicles.tsv（model -> mm3_lo64），按分类整理。
const VehicleEntry kSuper[] = {
    {"'96 Pegassi Infernus", 0x541613F9417C82BAull},
    {"Bravado Banshee", 0x4892BE1F9E76DE37ull},
    {"Pfister Comet S2", 0xF061C09618DF81F2ull},
    {"Progen Emerus", 0x9132B1FA6B156C7Cull},
    {"Piccia Furia", 0x53A3F4AE497E0C3Bull},
    {"Grotti Carbonizzare", 0xAB50F48174204E80ull},
    {"'95 Grotti Cheetah", 0xA7F6AF9F0637077Cull},
    {"Invetero Coquette D10", 0x96F79E5E3405B7E9ull},
    {"Invetero Coquette", 0xEAAF21F38026627Dull},
    {"'88 Pfister Comet", 0xD13C87879EDBAE35ull},
};

const VehicleEntry kSports[] = {
    {"Emperor Sultan", 0x17E47FD641C94862ull},
    {"'90 Annis Elegy", 0xD3A19CECE719C563ull},
    {"'85 Karin Futo", 0x4C4015FEB328AF2Cull},
    {"'19 Bravado Buffalo", 0x006FB8715D528CAEull},
    {"Obey 8F Drafter", 0x23C17EE8ED35894Aull},
    {"Pfister Growler", 0x45F41128D3E3CCE2ull},
    {"Fathom FR36", 0xD8AD81C94214C243ull},
    {"Dinka Chavos XS", 0x08B52B6B0C6D8F2Cull},
};

const VehicleEntry kMuscle[] = {
    {"Vapid Dominator", 0x01A1AE9AB2380F78ull},
    {"Vapid Dominator ASP", 0xC9B18CF6B7CCF553ull},
    {"Vapid Dominator GT", 0x72D7BF7ED381CA0Cull},
    {"'65 Vapid Dominator", 0x5C47104599AA0B25ull},
    {"'69 Bravado Gauntlet Custom", 0x89A0FB6C8537830Eull},
    {"'65 Albany Buccaneer", 0x5E9E7A5F19DC7A1Aull},
    {"'65 Dundreary Chino", 0x6B51DDE796318472ull},
    {"'72 Schyster Deviant", 0xA6476A758597B199ull},
    {"Blade 500", 0x0AF5430C4343839Eull},
    {"'70 Vapid Ganado", 0x65A46D35B8A9CFADull},
};

const VehicleEntry kSedan[] = {
    {"Declasse Akane", 0x81C17FD1616D25F4ull},
    {"Karin Allander", 0xF6A2671DB763F034ull},
    {"Karin Asterope GZ", 0x3E06C57806FDECD2ull},
    {"'85 Albany Emperor", 0x8DB3B5E206EACA67ull},
    {"'98 Karin Feroci", 0x096412BE222F408Bull},
    {"Rugger Fortune", 0x14B868D41CBF2B96ull},
    {"'92 Willard Grouse", 0xD9B8ECE077B55D68ull},
    {"'55 Declasse Bobcat 500", 0xB9B9435DF4F32CE5ull},
    {"'85 Dinka Blista", 0x2C2AED8CDC208C27ull},
};

const VehicleEntry kSuv[] = {
    {"Vapid Aleutian", 0x96CED66C211414EDull},
    {"Gallivanter Baller", 0xAC66DA55BED1EB5Full},
    {"Gallivanter Baller ST-D", 0x40992EE4E6B8203Dull},
    {"Bravado Bison", 0x81BDC927EE9C8D03ull},
    {"'84 Declasse Bobcat XL", 0x5003005B5D442414ull},
    {"Albany Cavalcade XL", 0xE10EC77986103679ull},
    {"Vapid Caracara 4x4", 0x72FF33CB56CBAFCBull},
    {"Declasse Granger", 0x1226EFAFEE3CCE80ull},
    {"'82 Canis Crawler", 0xAEBBE86DFF3FAC68ull},
    {"Declasse Granger 3600LX", 0xEAA63C6E490A96D5ull},
};

const VehicleEntry kBike[] = {
    {"LCC Avarus", 0x94A0AD092C470C9Dull},
    {"'72 Western Cliffhanger", 0x0664E3ECEF2012C2ull},
    {"Dinka Double-T", 0xBBE573F0B7DA49A8ull},
    {"'72 Dinka Enduro", 0xC63881012176A9D4ull},
    {"Principe Esskey", 0x87B6C9B709DD0B2Full},
    {"Übermacht FCR 1000", 0xC7F646CD87F9A2F4ull},
    {"Nagasaki Street Blazer", 0xF72D33977C9E3BBBull},
    {"Tuff BMX", 0x70D54E4D43616BCBull},
};

const VehicleEntry kCommercial[] = {
    {"Whiffler Airport Bus", 0xEEBAE6AD3830E800ull},
    {"Brute Boxville", 0xEFBDE46D13A6E565ull},
    {"MTL Pumper", 0x9F174535F0776A5Bull},
    {"Cartright Hauler", 0xA2D98D0BFF75BABBull},
    {"MTL CR5013", 0xF93024C990FA5BEEull},
    {"HVY Bulldozer", 0xDB4399E43A1C19DEull},
    {"B3000 Excavator", 0xC5D7B9CD1CA9D5DEull},
    {"Lifta", 0x1E24E10BAA8F013Aull},
    {"Dump", 0x14A504B2366C4081ull},
    {"HVY Airtug", 0xF5CCDB992CA0BFD0ull},
};

const VehicleEntry kAir[] = {
    {"Bottcher Buzzard", 0x964E35F77D2E6F77ull},
    {"Hauners Cargobob", 0x27169B29EB40B641ull},
    {"Mammoth Dodo", 0xAFBE251620DAF34Dull},
    {"Bottcher Duster", 0xA44599A225B944EEull},
    {"Lapwing 300-H", 0x01707A893E970344ull},
};

const VehicleEntry kBoat[] = {
    {"Airgator Airboat 09", 0x10880FEC5B245C35ull},
    {"Dingus Como", 0xCA0D7CD291657C2Aull},
    {"Dingus Garda", 0x12AD0BECCB5DE87Cull},
    {"Seashark Azure", 0x56A1339AB42CC155ull},
    {"Bombora S23 CCS", 0xC82C4ABAAC7897A2ull},
};

const VehicleEntry kSpecial[] = {
    {"Declasse Ambulance", 0x3B0670BEA7102573ull},
    {"Hauners APC", 0x3E44C05A19E2EBBDull},
    {"Hauners Brigade", 0x813B4B530E463889ull},
    {"'77 BF Bandito", 0xAE4C6DB4025AB2FEull},
    {"'32 Vapid Golfer", 0xB59FFDA014CF5C1Aull},
    {"Maibatsu Caddy", 0x7859CDC26928CE2Dull},
};

const Category kCategories[] = {
    {"超跑", kSuper, std::size(kSuper)},
    {"跑车", kSports, std::size(kSports)},
    {"肌肉车", kMuscle, std::size(kMuscle)},
    {"轿车", kSedan, std::size(kSedan)},
    {"SUV 与越野", kSuv, std::size(kSuv)},
    {"摩托与自行车", kBike, std::size(kBike)},
    {"商用与重型", kCommercial, std::size(kCommercial)},
    {"飞机", kAir, std::size(kAir)},
    {"船", kBoat, std::size(kBoat)},
    {"服务与特种", kSpecial, std::size(kSpecial)},
};

constexpr std::size_t kCategoryCount = sizeof(kCategories) / sizeof(kCategories[0]);

// 等待一次生成任务的结果（新出现的、出现在生成点附近的车）。
struct Pending {
    std::uint64_t task = 0;
    std::uint64_t pin = 0;
    Vec3 pos{};
    bool sitIn = false;
    unsigned started = 0;
    std::vector<shvi_entity_ref> before;
};

struct PlayerState {
    bool god = false;
    bool lockHealth = false;
    bool noRagdoll = false;
    bool frozen = false;
    int maxHealth = 200;
    int wantedMax = 5;
    Vec3 saved{0, 0, 0, 0};
    float savedHeading = 0.0f;
    bool hasSaved = false;
    float tx = 0.0f, ty = 0.0f, tz = 0.0f;
};

struct VehicleState {
    bool sitIn = false;
    std::vector<shvi_entity_ref> tracked;
    std::vector<Pending> pending;
};

// 自由视角：脚本相机（trainer 已在 1.0.2.1 上验证过这条路径）。
constexpr std::uint32_t kScriptedCamera = 0x019286A9u;  // default_scripted_camera
constexpr std::uint32_t kLookLR = 0xA987235Fu;          // INPUT_LOOK_LR
constexpr std::uint32_t kLookUD = 0xD2047988u;          // INPUT_LOOK_UD
constexpr float kDegToRad = 0.017453292f;
constexpr float kFrameDt = 1.0f / 60.0f;

struct CameraState {
    bool on = false;            // 自由视角
    bool follow = false;        // 跟随视角：镜头锁在角色身上
    bool noShake = false;
    float speed = 8.0f;
    float sensitivity = 0.4f;   // 通用旋转灵敏度（0.1-10.0，越大转得越快）
    float distance = 4.0f;      // 跟随距离（米）
    float offsetX = 0.0f;       // 跟随焦点偏移：屏幕右方（米）
    float offsetY = 0.0f;       // 跟随焦点偏移：世界上方（米）
    float offsetZ = 0.0f;       // 跟随焦点偏移：视线前后（米，正 = 远离镜头）
    bool smooth = true;         // 镜头平滑（默认开）
    float smoothTime = 0.12f;   // 平滑时长（秒，越大越“拖”）
    Vec3 smoothPos{};
    Vec3 smoothRot{};
    Vec3 smoothLook{};
    bool smoothInit = false;
    float fov = 60.0f;
    std::int32_t cam = 0;
    std::int32_t pendingDestroy = 0;
    shvi_entity_ref frozenRef{};
    shvi_entity_ref unfreezeRef{};
    int unfreezeFrames = 0;     // 关闭镜头后继续补发解冻的帧数
    Vec3 pos{};
    Vec3 rot{};
};

struct State {
    PlayerState player;
    VehicleState vehicle;
    CameraState camera;
    unsigned frames = 0;
    char notice[192] = {};
    unsigned noticeAt = 0;
};

State g;
ui::InputQueue g_input;
std::unique_ptr<ui::Menu> g_menu;
std::vector<int> g_path;
bool g_wasOpen = false;
std::atomic<bool> g_keys[256] = {};

bool KeyDown(int vk) { return g_keys[vk & 0xFF].load(std::memory_order_relaxed); }

// 键盘既喂菜单队列，也记录按键状态（自由视角用）。
void OnKeyEvent(std::uint32_t key, int down, void*) {
    if (key < 256) g_keys[key].store(down != 0, std::memory_order_relaxed);
    ui::InputQueue::OnKey(key, down, &g_input);
}

shvi_entity_ref Ped() { return A::PLAYER_PED_ID(); }
bool Alive(const shvi_entity_ref& e) { return e.lo != 0 || e.hi != 0; }

void Notice(const char* fmt, ...) {
    std::va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(g.notice, sizeof(g.notice), fmt, ap);
    va_end(ap);
    g.noticeAt = static_cast<unsigned>(A::GET_GAME_TIMER());
}

// ===== 玩家 ================================================================

void Heal() {
    const shvi_entity_ref ped = Ped();
    if (!Alive(ped)) return;
    const int maxHealth = std::max<int>(g.player.maxHealth, A::GET_ENTITY_MAX_HEALTH(ped, false));
    A::SET_PED_MAX_HEALTH(ped, maxHealth);
    A::SET_ENTITY_HEALTH(ped, maxHealth, shvi_entity_ref{0, 0}, false, false);
    Notice("已治疗，生命值已补满（%d）", maxHealth);
}

void ApplyMaxHealth() {
    const shvi_entity_ref ped = Ped();
    if (!Alive(ped)) return;
    const int maxHealth = std::max<int>(g.player.maxHealth, 200);
    A::SET_PED_MAX_HEALTH(ped, maxHealth);
    A::SET_ENTITY_HEALTH(ped, maxHealth, shvi_entity_ref{0, 0}, false, false);
    Notice("最大生命值已设为 %d", maxHealth);
}

void ClearWanted() {
    const shvi_entity_ref ped = Ped();
    if (!Alive(ped)) return;
    A::CLEAR_PLAYER_WANTED_LEVEL(ped);
    Notice("通缉已清除");
}

void ApplyWantedMax() {
    A::SET_MAX_WANTED_LEVEL(g.player.wantedMax);
    if (g.player.wantedMax == 0) Notice("通缉上限已设为 0（不会再有通缉）");
    else Notice("通缉上限已设为 %d 星", g.player.wantedMax);
}

void SavePosition() {
    const shvi_entity_ref ped = Ped();
    if (!Alive(ped)) return;
    g.player.saved = A::GET_ENTITY_COORDS(ped, true);
    g.player.savedHeading = A::GET_ENTITY_HEADING(ped);  // 弧度
    g.player.hasSaved = true;
    Notice("已记录位置（%.0f, %.0f, %.0f）", g.player.saved.x, g.player.saved.y, g.player.saved.z);
}

bool Teleport(const Vec3& target) {
    const int player = A::GET_PLAYER_INDEX();
    if (player < 0) {
        Notice("传送失败：拿不到玩家索引");
        return false;
    }
    // 2026-12-06 在 1.0.2.1 上验证过的参数：(1,1,1,0,0,1)。
    A::START_PLAYER_TELEPORT(player, target, A::GET_ENTITY_HEADING(Ped()), true, true, true, false, false, true);
    return true;
}

void TeleportSaved() {
    if (!g.player.hasSaved) {
        Notice("还没有记录位置，先点“记录当前位置”");
        return;
    }
    if (Teleport(g.player.saved)) Notice("正在传送回记录点…");
}

void TeleportXYZ() {
    if (Teleport(Vec3{g.player.tx, g.player.ty, g.player.tz, 0.0f}))
        Notice("正在传送到（%.0f, %.0f, %.0f）…", g.player.tx, g.player.ty, g.player.tz);
}

void EnterNearestVehicle() {
    const shvi_entity_ref ped = Ped();
    if (!Alive(ped)) return;
    const shvi_entity_ref vehicle = A::GET_CLOSEST_VEHICLE(A::GET_ENTITY_COORDS(ped, true), 100.0f, 0, 70);
    if (!Alive(vehicle)) {
        Notice("附近 100 米内没有载具");
        return;
    }
    A::SET_PED_INTO_VEHICLE(ped, vehicle, -1);
    Notice("已坐入最近的载具");
}

// 每 20 帧把开关状态重新应用到玩家身上。
void ApplyState() {
    const shvi_entity_ref ped = Ped();
    if (!Alive(ped)) return;
    A::SET_ENTITY_INVINCIBLE(ped, g.player.god);
    A::SET_ENTITY_CAN_BE_DAMAGED(ped, !g.player.lockHealth);
    A::SET_PED_CAN_RAGDOLL(ped, !g.player.noRagdoll);
    A::FREEZE_ENTITY_POSITION(ped, g.player.frozen || g.camera.on);
    if (g.player.maxHealth > 200) {
        if (A::GET_ENTITY_MAX_HEALTH(ped, false) != g.player.maxHealth) A::SET_PED_MAX_HEALTH(ped, g.player.maxHealth);
        if (A::GET_ENTITY_HEALTH(ped) < g.player.maxHealth) {
            A::SET_ENTITY_HEALTH(ped, g.player.maxHealth, shvi_entity_ref{0, 0}, false, false);
        }
    }
}

// ===== 载具 ================================================================

bool InList(const std::vector<shvi_entity_ref>& list, const shvi_entity_ref& e) {
    for (const auto& r : list) {
        if (r.lo == e.lo && r.hi == e.hi) return true;
    }
    return false;
}

std::vector<shvi_entity_ref> VehicleSnapshot() {
    std::vector<shvi_entity_ref> out(static_cast<std::size_t>(kMaxWorldVehicles));
    const int n = shvi::world_get_all(SHVI_ENTITY_VEHICLE, out.data(), kMaxWorldVehicles);
    if (n < 0) {
        out.clear();
        return out;
    }
    if (n < static_cast<int>(out.size())) out.resize(static_cast<std::size_t>(n));
    out.erase(std::remove_if(out.begin(), out.end(),
                             [](const shvi_entity_ref& r) { return r.lo == 0 && r.hi == 0; }),
              out.end());
    return out;
}

Vec3 BasePosition() {
    const shvi_entity_ref ped = Ped();
    const Vec3 p = A::GET_ENTITY_COORDS(ped, true);
    const Vec3 forward = A::GET_ENTITY_FORWARD_VECTOR(ped);
    Vec3 out{};
    out.x = p.x + forward.x * 6.0f;
    out.y = p.y + forward.y * 6.0f;
    out.z = p.z + 0.2f;
    return out;
}

void RebuildMenu();

bool SpawnVehicle(const VehicleEntry& model, bool sitIn) {
    const shvi_api* api = shvi::api();
    if (!api || !SHVI_API_HAS(api, script_function_call)) {
        Notice("当前环境不支持脚本调用，无法生成载具");
        return false;
    }
    const shvi_entity_ref ped = Ped();
    if (!Alive(ped)) {
        Notice("找不到玩家角色");
        return false;
    }
    const Vec3 pos = BasePosition();

    // 13 个参数里前 12 个是数据块，最后一个是预留的 Task 句柄。
    std::uint64_t block[12] = {};
    block[0] = model.key;                                            // 模型
    block[3] = 0xFFFFFFFFull << 32;                                 // -1
    block[4] = shvi_f2u(pos.x) | (shvi_f2u(pos.y) << 32);           // 位置 XY
    block[5] = shvi_f2u(pos.z);                                     // 位置 Z
    block[6] = shvi_f2u(A::GET_ENTITY_HEADING(ped));                // 朝向（弧度）
    block[7] = 1ull << 16;
    block[8] = 1ull << 40;
    block[10] = static_cast<std::uint64_t>(shvi_f2u(-1.0f)) << 32;  // -1.0f

    std::uint64_t args[13] = {};
    std::memcpy(args, block, sizeof(block));

    std::uint64_t task = 0;
    const int rc = shvi::script_function_call(kNativeModule, kCreateVehicleWrapper, args, 13, &task, 1);
    if (rc != SHVI_OK) {
        Notice("生成失败（错误码 %d）", rc);
        return false;
    }

    Pending p;
    p.task = task;
    p.pos = pos;
    p.sitIn = sitIn;
    p.started = static_cast<unsigned>(A::GET_GAME_TIMER());
    p.before = VehicleSnapshot();
    if (SHVI_API_HAS(api, script_object_pin)) shvi::script_object_pin(task, &p.pin);
    g.vehicle.pending.push_back(std::move(p));
    Notice("正在生成：%s", model.label);
    return true;
}

// 等新的载具出现在世界里，把它记进已生成列表。
void UpdatePending() {
    if (g.vehicle.pending.empty()) return;
    const std::vector<shvi_entity_ref> world = VehicleSnapshot();
    const int now = A::GET_GAME_TIMER();
    bool changed = false;
    for (std::size_t i = 0; i < g.vehicle.pending.size();) {
        Pending& p = g.vehicle.pending[i];
        bool done = false;
        for (const auto& v : world) {
            if (InList(p.before, v)) continue;
            const Vec3 vp = A::GET_ENTITY_COORDS(v, true);
            const float dx = vp.x - p.pos.x;
            const float dy = vp.y - p.pos.y;
            const float dz = vp.z - p.pos.z;
            if (dx * dx + dy * dy + dz * dz > 15.0f * 15.0f) continue;
            if (p.sitIn) A::SET_PED_INTO_VEHICLE(Ped(), v, -1);
            if (p.pin) shvi::script_object_unpin(p.pin);
            g.vehicle.tracked.push_back(v);
            if (g.vehicle.tracked.size() > kMaxTracked) g.vehicle.tracked.erase(g.vehicle.tracked.begin());
            done = true;
            break;
        }
        if (done) {
            g.vehicle.pending.erase(g.vehicle.pending.begin() + static_cast<std::ptrdiff_t>(i));
            changed = true;
            continue;
        }
        if (static_cast<int>(now) - static_cast<int>(p.started) > 4000) {
            if (p.pin) shvi::script_object_unpin(p.pin);
            g.vehicle.pending.erase(g.vehicle.pending.begin() + static_cast<std::ptrdiff_t>(i));
            Notice("生成超时，换个位置或车型再试");
            changed = true;
            continue;
        }
        ++i;
    }
    if (changed) RebuildMenu();
}

void RemoveAllVehicles() {
    const std::vector<shvi_entity_ref> world = VehicleSnapshot();
    int removed = 0;
    for (const auto& r : g.vehicle.tracked) {
        if (!InList(world, r)) continue;
        shvi_entity_ref copy = r;
        A::DELETE_VEHICLE(shvi_p2u(&copy));  // 传引用地址，引擎会把引用清空
        ++removed;
    }
    for (auto& p : g.vehicle.pending) {
        if (p.pin) shvi::script_object_unpin(p.pin);
    }
    g.vehicle.pending.clear();
    g.vehicle.tracked.clear();
    RebuildMenu();
    Notice("已移除 %d 辆生成的载具", removed);
}

shvi_entity_ref CurrentVehicle() {
    const shvi_entity_ref ped = Ped();
    if (!Alive(ped)) return shvi_entity_ref{0, 0};
    return A::GET_VEHICLE_PED_IS_USING(ped, false);
}

void RepairCurrent() {
    const shvi_entity_ref v = CurrentVehicle();
    if (!Alive(v)) {
        Notice("当前没有坐在载具里");
        return;
    }
    A::SET_VEHICLE_FIXED(v);
    A::SET_VEHICLE_ENGINE_HEALTH(v, 1000.0f);
    A::SET_VEHICLE_UNDRIVEABLE(v, false);
    Notice("当前载具已修复");
}

void WashCurrent() {
    const shvi_entity_ref v = CurrentVehicle();
    if (!Alive(v)) {
        Notice("当前没有坐在载具里");
        return;
    }
    A::SET_VEHICLE_DIRT_LEVEL(v, 0.0f);
    Notice("当前载具已清洗");
}

void UnlockCurrent() {
    const shvi_entity_ref v = CurrentVehicle();
    if (!Alive(v)) {
        Notice("当前没有坐在载具里");
        return;
    }
    A::SET_VEHICLE_DOORS_LOCKED(v, 1);  // 1 = 解锁
    Notice("车门已解锁");
}

// ===== 摄像机 ==============================================================

// 相机旋转（度，x = 俯仰、z = 偏航）对应的视线方向。
Vec3 ForwardOf(const Vec3& rot) {
    const float yaw = rot.z * kDegToRad;
    const float pitch = rot.x * kDegToRad;
    return Vec3{-std::sin(yaw) * std::cos(pitch), std::cos(yaw) * std::cos(pitch), std::sin(pitch)};
}

Vec3 LerpVec(const Vec3& a, const Vec3& b, float t) {
    return Vec3{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}

void StopCamera() {
    CameraState& cam = g.camera;
    if (!cam.cam) return;
    A::RENDER_SCRIPT_CAMS(false, false, 0, true, false, 0);
    // 解冻：把创建时记下的实体和"当前"玩家角色都解一次，之后 3 秒每帧再补发。
    // 冻结期间玩家可能换过实体句柄（死亡/重生/上下车），只解一次容易漏，角色就"走不动"。
    const shvi_entity_ref frozen = cam.frozenRef;
    cam.frozenRef = shvi_entity_ref{};
    cam.unfreezeRef = frozen;
    cam.unfreezeFrames = 180;
    if (Alive(frozen)) A::FREEZE_ENTITY_POSITION(frozen, g.player.frozen);
    const shvi_entity_ref ped = Ped();
    if (Alive(ped)) A::FREEZE_ENTITY_POSITION(ped, g.player.frozen);
    cam.pendingDestroy = cam.cam;  // 相机归创建它的脚本所有，销毁要等一个能拥有实体的 tick
    cam.cam = 0;
    shvi::api()->log("camera: 已关闭，解冻角色并等待回收相机");
}

void StepCamera() {
    CameraState& cam = g.camera;
    if (cam.noShake) A::STOP_GAMEPLAY_CAM_SHAKING(true);

    // 关闭镜头后的收尾：重新声明不渲染脚本相机并补发解冻。
    // 有的会话里关掉渲染/冻结后游戏没立刻把控制还给角色，连续几秒重申一次最稳。
    if (cam.unfreezeFrames > 0 && !cam.on && !cam.follow) {
        A::RENDER_SCRIPT_CAMS(false, false, 0, true, false, 0);
        if (Alive(cam.unfreezeRef)) A::FREEZE_ENTITY_POSITION(cam.unfreezeRef, g.player.frozen);
        const shvi_entity_ref ped = Ped();
        if (Alive(ped)) A::FREEZE_ENTITY_POSITION(ped, g.player.frozen);
        --cam.unfreezeFrames;
    } else if (cam.on || cam.follow) {
        cam.unfreezeFrames = 0;
    }

    if (cam.pendingDestroy && shvi::script_owner_tick() == SHVI_OK) {
        A::DESTROY_CAM(cam.pendingDestroy, false);
        cam.pendingDestroy = 0;
    }

    // 两个开关同时打开时以跟随视角为准。
    if (cam.follow && cam.on) cam.on = false;
    const bool want = cam.on || cam.follow;

    if (!want) {
        if (cam.cam) {
            StopCamera();
            Notice("视角已关闭");
        }
        return;
    }

    if (!cam.cam) {
        if (shvi::script_owner_tick() != SHVI_OK) return;  // 还没轮到能拥有实体的脚本，下一帧再试
        const std::int32_t handle = A::CREATE_CAMERA(kScriptedCamera, true);
        if (!handle) {
            Notice("视角：创建相机失败");
            g.camera.on = false;
            g.camera.follow = false;
            return;
        }
        cam.cam = handle;
        cam.pos = A::GET_GAMEPLAY_CAM_COORD();
        cam.rot = A::GET_GAMEPLAY_CAM_ROT(2);
        if (cam.follow) {
            // 从"当前画面对着角色"反推我们的角度，避免 GET_GAMEPLAY_CAM_ROT 弧度/度歧义。
            const shvi_entity_ref pedRef = Ped();
            if (Alive(pedRef)) {
                const Vec3 p = A::GET_ENTITY_COORDS(pedRef, false);
                Vec3 d{p.x - cam.pos.x, p.y - cam.pos.y, p.z + 0.55f - cam.pos.z};
                const float len = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
                if (len > 0.01f) {
                    d.x /= len;
                    d.y /= len;
                    d.z /= len;
                    cam.rot.x = std::asin(std::clamp(d.z, -1.0f, 1.0f)) / kDegToRad;
                    cam.rot.z = std::atan2(-d.x, d.y) / kDegToRad;
                }
            }
        } else {  // 自由视角把角色钉住；跟随视角让角色继续走动
            cam.frozenRef = Ped();
            if (Alive(cam.frozenRef)) A::FREEZE_ENTITY_POSITION(cam.frozenRef, true);
        }
        A::SET_CAM_ACTIVE(cam.cam, true);
        A::RENDER_SCRIPT_CAMS(true, false, 0, true, false, 0);
        if (g_menu) g_menu->SetOpen(false);
        Notice(cam.follow ? "跟随视角已开启：角色可照常走动，右摇杆/鼠标绕角色转镜头，F4 打开菜单关闭"
                          : "自由视角已开启：WASD 移动、空格/Left Ctrl 升降、右摇杆/鼠标转镜头，F4 打开菜单关闭");
        return;
    }

    // 运行中切换模式时，冻结状态跟着换。
    if (cam.follow) {
        if (Alive(cam.frozenRef)) {
            A::FREEZE_ENTITY_POSITION(cam.frozenRef, g.player.frozen);
            cam.frozenRef = shvi_entity_ref{};
        }
    } else if (!Alive(cam.frozenRef)) {
        cam.frozenRef = Ped();
        if (Alive(cam.frozenRef)) A::FREEZE_ENTITY_POSITION(cam.frozenRef, true);
    }

    const bool browsing = g_menu && g_menu->IsOpen();  // 浏览菜单时镜头不动，方便操作
    if (!browsing) {
        const float lookLR = A::GET_CONTROL_NORMAL(0, kLookLR);
        const float lookUD = A::GET_CONTROL_NORMAL(0, kLookUD);
        const float turn = 90.0f * std::max(0.05f, cam.sensitivity);  // 度/秒
        cam.rot.z -= lookLR * turn * kFrameDt;
        cam.rot.x = std::clamp(cam.rot.x - lookUD * turn * kFrameDt, -89.0f, 89.0f);
    }

    Vec3 lookAt{};
    bool hasLookAt = false;
    if (cam.follow) {
        const shvi_entity_ref ped = Ped();
        if (!Alive(ped) || A::GET_ENTITY_HEALTH(ped) <= 0) {
            Notice("跟随视角：角色不可用，已关闭");
            g.camera.follow = false;
            return;
        }
        const Vec3 base = A::GET_ENTITY_COORDS(ped, false);
        const Vec3 forward = ForwardOf(cam.rot);
        const Vec3 right{std::cos(cam.rot.z * kDegToRad), std::sin(cam.rot.z * kDegToRad), 0.0f};
        // 焦点偏移：X = 屏幕左右、Y = 世界上方、Z = 视线前后（角色随之偏离屏幕正中）。
        const Vec3 focus{base.x + right.x * cam.offsetX + forward.x * cam.offsetZ,
                         base.y + right.y * cam.offsetX + forward.y * cam.offsetZ,
                         base.z + 0.55f + cam.offsetY + forward.z * cam.offsetZ};
        cam.pos = Vec3{focus.x - forward.x * cam.distance, focus.y - forward.y * cam.distance,
                       focus.z - forward.z * cam.distance};
        lookAt = focus;
        hasLookAt = true;
    } else if (!browsing) {
        // 方向用我们自己的角度算，渲染时再让引擎"对准 pos + forward*20"（见下），
        // 这样 W 一定沿画面正前方走，不再受 SET_CAM_ROT 旋转次序/单位的影响。
        const Vec3 forward = ForwardOf(cam.rot);
        const Vec3 right{std::cos(cam.rot.z * kDegToRad), std::sin(cam.rot.z * kDegToRad), 0.0f};
        const float step = cam.speed * kFrameDt;
        const float fwd = static_cast<float>(KeyDown(0x57)) - static_cast<float>(KeyDown(0x53));   // W / S
        const float side = static_cast<float>(KeyDown(0x44)) - static_cast<float>(KeyDown(0x41));  // D / A
        const float up = static_cast<float>(KeyDown(0x20)) - static_cast<float>(KeyDown(0xA2));    // 空格 / Left Ctrl
        cam.pos.x += forward.x * fwd * step + right.x * side * step;
        cam.pos.y += forward.y * fwd * step + right.y * side * step;
        cam.pos.z += forward.z * fwd * step + up * step;
    }

    // 平滑：对位置 / 朝向 / 焦点做指数阻尼；关闭开关时保持原来的瞬时跟随。
    Vec3 outPos = cam.pos;
    Vec3 outRot = cam.rot;
    Vec3 outLook = lookAt;
    if (cam.smooth) {
        if (!cam.smoothInit) {
            cam.smoothPos = outPos;
            cam.smoothRot = outRot;
            cam.smoothLook = lookAt;
            cam.smoothInit = true;
        }
        const float alpha = 1.0f - std::exp(-kFrameDt / std::max(0.01f, cam.smoothTime));
        cam.smoothPos = LerpVec(cam.smoothPos, outPos, alpha);
        cam.smoothRot.x += (outRot.x - cam.smoothRot.x) * alpha;
        cam.smoothRot.y += (outRot.y - cam.smoothRot.y) * alpha;
        float dz = outRot.z - cam.smoothRot.z;
        while (dz > 180.0f) dz -= 360.0f;
        while (dz < -180.0f) dz += 360.0f;
        cam.smoothRot.z += dz * alpha;
        outPos = cam.smoothPos;
        outRot = cam.smoothRot;
        if (hasLookAt) {
            cam.smoothLook = LerpVec(cam.smoothLook, lookAt, alpha);
            outLook = cam.smoothLook;
        }
    } else {
        cam.smoothInit = false;
    }

    Vec3 renderLook = outLook;
    bool renderAim = hasLookAt;
    if (!renderAim && !cam.follow) {
        // 自由视角也交给引擎对准一个前向点：朝向 = "位置 -> 前向点"，
        // W 用的 forward 是同一个向量，画面正前方和移动方向就永远一致。
        const Vec3 f = ForwardOf(outRot);
        renderLook = Vec3{outPos.x + f.x * 20.0f, outPos.y + f.y * 20.0f, outPos.z + f.z * 20.0f};
        renderAim = true;
    }
    A::SET_CAM_COORD(cam.cam, outPos, false);
    static const bool hasPointAt = shvi::api()->native_exists(shvi::sdk::EngineHash("POINT_CAM_AT_COORD"));
    if (renderAim && hasPointAt) {
        // 位置绕焦点走、朝向由引擎对准焦点：这才是真正的"绕着角色固定点公转"。
        A::POINT_CAM_AT_COORD(cam.cam, renderLook);
    } else {
        A::SET_CAM_ROT(cam.cam, outRot, 2, false);
    }
    A::SET_CAM_FOV(cam.cam, cam.fov);

    if ((g.frames % 120u) == 0u) {  // 诊断：我们的角度/位置、真正发给引擎的瞄准点、摇杆输入
        const Vec3 f = ForwardOf(outRot);
        char dbg[320];
        std::snprintf(dbg, sizeof(dbg), "camera: %s rot=%.1f/%.1f pos=%.1f/%.1f/%.1f fwd=%.2f/%.2f/%.2f stick=%.2f/%.2f",
                      cam.follow ? "follow" : "free", cam.rot.x, cam.rot.z, outPos.x, outPos.y, outPos.z, f.x, f.y,
                      f.z, A::GET_CONTROL_NORMAL(0, kLookLR), A::GET_CONTROL_NORMAL(0, kLookUD));
        shvi::api()->log(dbg);
    }
}

// ===== 菜单 ================================================================

// 手动兜底：镜头关掉后如果角色还动不了，点这个强行把冻结清掉。
void ForceUnfreeze() {
    const shvi_entity_ref ped = Ped();
    if (Alive(ped)) A::FREEZE_ENTITY_POSITION(ped, false);
    if (Alive(g.camera.unfreezeRef)) A::FREEZE_ENTITY_POSITION(g.camera.unfreezeRef, false);
    g.camera.frozenRef = shvi_entity_ref{};
    g.camera.unfreezeFrames = 0;
    g.player.frozen = false;
    Notice("已解冻角色，可以移动了");
}

void BuildMenu() {
    auto menu = std::make_unique<ui::Menu>("GTAVI作弊菜单");
    ui::Page& root = menu->Root();
    ui::Page& player = menu->AddPage("玩家");
    ui::Page& vehicle = menu->AddPage("载具");
    ui::Page& camera = menu->AddPage("摄像机");
    ui::Page* categoryPages[kCategoryCount] = {};
    for (std::size_t i = 0; i < kCategoryCount; ++i) {
        categoryPages[i] = &menu->AddPage(kCategories[i].title);
    }

    root.Submenu("玩家", player).Hint("生命、通缉、位置、载具交互")
        .Submenu("载具", vehicle).Hint("生成、管理、修复")
        .Submenu("摄像机", camera).Hint("镜头参数、自由视角、跟随视角")
        .Button("关闭菜单", [] {
            if (g_menu) g_menu->SetOpen(false);
        });

    // ---- 玩家
    player.Section("生命")
        .Button("治疗并补满", &Heal)
        .Hint("把生命值恢复到最大值")
        .Toggle("无敌模式", &g.player.god)
        .Hint("开启后不会受到任何伤害")
        .Toggle("锁定生命", &g.player.lockHealth)
        .Hint("受到伤害时生命值不下降")
        .Int("最大生命值", &g.player.maxHealth, 200, 10000, 50, &ApplyMaxHealth)
        .Hint("200-10000，每 50 一档，修改后立即补满")
        .Toggle("禁止布娃娃", &g.player.noRagdoll)
        .Hint("被车撞、被炸时不会倒地")
        .Section("通缉")
        .Button("清除通缉", &ClearWanted)
        .Hint("清空当前的星级")
        .Int("通缉上限", &g.player.wantedMax, 0, 5, 1, &ApplyWantedMax)
        .Hint("0 = 完全无通缉，5 = 正常")
        .Section("位置")
        .Button("记录当前位置", &SavePosition)
        .Hint("把当前位置和朝向记下来")
        .Button("传送回记录点", &TeleportSaved)
        .Hint("传送到刚才记录的位置")
        .Float("传送 X", &g.player.tx, -12000.0f, 12000.0f, 1.0f, 1)
        .Float("传送 Y", &g.player.ty, -12000.0f, 12000.0f, 1.0f, 1)
        .Float("传送 Z", &g.player.tz, -1000.0f, 6000.0f, 1.0f, 1)
        .Button("传送到坐标", &TeleportXYZ)
        .Hint("左/右调整 X/Y/Z，然后执行")
        .Section("载具")
        .Button("坐入最近载具", &EnterNearestVehicle)
        .Hint("把玩家放进 100 米内最近的载具")
        .Section("世界")
        .Toggle("冻结位置", &g.player.frozen)
        .Hint("把角色固定在原地，关闭后恢复")
        .Button("解冻角色（镜头关掉后动不了时用）", &ForceUnfreeze)
        .Hint("强制恢复角色移动；自由视角关闭后如果还动不了就点这个");

    // ---- 载具
    char countText[64];
    std::snprintf(countText, sizeof(countText), "已生成载具：%d 辆", static_cast<int>(g.vehicle.tracked.size()));
    vehicle.Section(countText)
        .Button("移除所有生成的载具", &RemoveAllVehicles)
        .Hint("删除本菜单生成的全部载具")
        .Section("生成")
        .Toggle("生成后自动坐入", &g.vehicle.sitIn)
        .Hint("开启后，生成的车会自动把玩家放上驾驶位")
        .Section("载具分类（回车直接生成）");
    for (std::size_t i = 0; i < kCategoryCount; ++i) {
        vehicle.Submenu(kCategories[i].title, *categoryPages[i]).Hint("回车生成");
    }
    vehicle.Section("当前载具")
        .Button("修复当前载具", &RepairCurrent)
        .Hint("修复引擎和车身")
        .Button("清洗当前载具", &WashCurrent)
        .Hint("把车身清洗干净")
        .Button("解锁车门", &UnlockCurrent)
        .Hint("解锁当前载具的所有车门");

    // ---- 分类列表：每一辆车就是一个按钮，回车直接生成
    for (std::size_t i = 0; i < kCategoryCount; ++i) {
        ui::Page& page = *categoryPages[i];
        const Category& cat = kCategories[i];
        for (std::size_t j = 0; j < cat.count; ++j) {
            const VehicleEntry* entry = &cat.vehicles[j];
            page.Button(entry->label, [entry] { SpawnVehicle(*entry, g.vehicle.sitIn); });
        }
    }

    // ---- 摄像机：通用镜头参数放最上面，自由/跟随各一组
    camera.Section("镜头")
        .Float("旋转灵敏度", &g.camera.sensitivity, 0.1f, 10.0f, 0.05f, 2)
        .Hint("自由视角和跟随视角共用的转镜头速度；太快调小、太慢调大")
        .Float("视野 (FOV)", &g.camera.fov, 30.0f, 170.0f, 1.0f, 0)
        .Hint("只对脚本相机生效，游戏原生的第三人称 FOV 改不了")
        .Toggle("关闭镜头抖动", &g.camera.noShake)
        .Hint("每帧清除镜头抖动（爆炸、撞击时的晃动）")
        .Toggle("镜头平滑", &g.camera.smooth)
        .Hint("默认开启：移动、旋转、焦点偏移都带一点缓冲；关掉就是瞬间跟随（原来的效果）")
        .Float("平滑时长", &g.camera.smoothTime, 0.02f, 0.30f, 0.01f, 2)
        .Hint("越大越顺滑也越拖，0.12 秒左右比较自然")
        .Section("自由视角")
        .Toggle("开启自由视角", &g.camera.on)
        .Hint("脱离角色自由观察：WASD 移动、空格/Left Ctrl 升降、右摇杆/鼠标转视角；开启后菜单自动关闭，按 F4 可再打开")
        .Float("移动速度", &g.camera.speed, 0.5f, 30.0f, 0.5f, 1)
        .Hint("自由视角每秒移动的米数")
        .Section("跟随视角")
        .Toggle("固定在角色身上", &g.camera.follow)
        .Hint("镜头锁在角色身上，游戏原生镜头控制失效，角色仍可正常走动；镜头绕着角色这个固定点公转")
        .Float("跟随距离", &g.camera.distance, -30.0f, 30.0f, 0.01f, 1)
        .Hint("镜头离角色的距离，单位米；负数把镜头放到角色正面")
        .Float("焦点偏移 X", &g.camera.offsetX, -10.0f, 10.0f, 0.05f, 1)
        .Hint("把公转的固定点往屏幕左右挪，角色就不在正中间了")
        .Float("焦点偏移 Y", &g.camera.offsetY, -10.0f, 10.0f, 0.05f, 1)
        .Hint("把固定点往世界上/下挪")
        .Float("焦点偏移 Z", &g.camera.offsetZ, -10.0f, 10.0f, 0.05f, 1)
        .Hint("把固定点沿视线前后挪（正 = 远离镜头）");

    menu->RestorePath(g_path);
    menu->SetOpen(g_wasOpen);
    g_menu = std::move(menu);
}

void RebuildMenu() {
    if (g_menu) {
        g_path = g_menu->Path();
        g_wasOpen = g_menu->IsOpen();
    }
    BuildMenu();
}

void DrawNotice(ui::Backend& backend) {
    if (g.notice[0] == '\0') return;
    const unsigned now = static_cast<unsigned>(A::GET_GAME_TIMER());
    if (now < g.noticeAt || now - g.noticeAt > 3000u) {
        g.notice[0] = '\0';
        return;
    }
    ui::DrawCmd d;
    d.kind = ui::DrawCmd::Text;
    d.text = g.notice;
    d.x = 0.012f;
    d.y = 0.86f;
    d.scale = 0.36f;
    d.color = ui::Color{255, 235, 140, 255};
    backend.Draw(d);
}

void ScriptMain(void*) {
    ui::Style style;
    shvi::vi::EngineBackend backend;
    BuildMenu();
    shvi::api()->log("cheats: 菜单已启动，F4 打开菜单（玩家 / 载具 / 摄像机）");
    for (;;) {
        for (ui::Action a; (a = g_input.Pop()) != ui::Action::None;) g_menu->Handle(a);
        if (g_menu->IsOpen()) shvi::vi::DisableMenuControls();

        ++g.frames;
        if ((g.frames % 20u) == 0u) ApplyState();
        if (!g.vehicle.pending.empty() && (g.frames % 10u) == 0u) UpdatePending();
        StepCamera();

        DrawNotice(backend);
        ui::Submit(backend, g_menu->Layout(style));
        shvi::wait(0);
    }
}

}  // namespace

extern "C" SHVI_PLUGIN_EXPORT int shvi_plugin_load(const shvi_api* a) {
    if (!shvi_api_compatible(a)) return SHVI_E_ABI_MISMATCH;
    shvi::api() = a;
    const int rc = a->keyboard_register(&OnKeyEvent, nullptr);
    if (rc != SHVI_OK) return rc;
    return a->script_register(SHVI_THIS_MODULE, ScriptMain, nullptr);
}
