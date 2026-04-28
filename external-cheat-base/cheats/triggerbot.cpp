#include "triggerbot.h"
#include "../yolo/yolo.h"
#include "../capture/screen_capture.h"

#include <chrono>
#include <cmath>
#include <vector>

namespace off    = cs2_dumper::offsets::client_dll;
namespace schema = cs2_dumper::schemas::client_dll;

// File-local YOLO state. The detector is heavy (holds an ORT session), so it
// lives here as a static and is initialized once via triggerbot::init_yolo.
namespace { yolo::Detector g_yolo; }

static constexpr ptrdiff_t CHUNK_OFFSET  = 0x10;
static constexpr ptrdiff_t IDENTITY_SIZE = 0x78;
static constexpr int       MAX_CONTROLLERS = 64;

// Returns true if the shot was sent, false if rate-limited.
static bool DoShoot()
{
    static auto s_last = std::chrono::steady_clock::now() - std::chrono::seconds(10);
    auto now = std::chrono::steady_clock::now();
    if (std::chrono::duration_cast<std::chrono::milliseconds>(now - s_last).count()
            < triggerbot::shot_delay_ms)
        return false;
    s_last = now;

    INPUT inputs[2] = {};
    inputs[0].type       = INPUT_MOUSE;
    inputs[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    inputs[1].type       = INPUT_MOUSE;
    inputs[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(2, inputs, sizeof(INPUT));
    return true;
}

// Resolve an entity index → entity pointer via the entity list.
// Rejects null pointers and the all-F sentinel pattern from cleared slots.
static uintptr_t LookupEntity(uintptr_t entity_list, int idx)
{
    if (idx < 1 || idx >= MAX_CONTROLLERS * 1024)
        return 0;

    int chunk = idx >> 9;
    int slot  = idx & 0x1FF;

    uintptr_t chunk_desc = memory::Read<uintptr_t>(entity_list + 0x8 * chunk + CHUNK_OFFSET);
    if (!chunk_desc)
        return 0;

    uintptr_t base   = chunk_desc + IDENTITY_SIZE * slot;
    uintptr_t entity = memory::Read<uintptr_t>(base + 0x00);
    if (!entity || (entity & 0xFFFFFFFF) == 0xFFFFFFFF)
        return 0;

    return entity;
}

static triggerbot::Vec3 AnglesToVector(triggerbot::QAngle a)
{
    constexpr float DEG2RAD = 3.14159265f / 180.0f;
    float p = a.pitch * DEG2RAD;
    float y = a.yaw   * DEG2RAD;
    float cp = cosf(p);
    return { cp * cosf(y), cp * sinf(y), -sinf(p) };
}

static triggerbot::Vec3 GetEyePos(uintptr_t pawn)
{
    uintptr_t node = memory::Read<uintptr_t>(pawn + schema::C_BaseEntity::m_pGameSceneNode);
    if (!node)
        return { 0, 0, 0 };

    triggerbot::Vec3 origin = memory::Read<triggerbot::Vec3>(node + schema::CGameSceneNode::m_vecAbsOrigin);
    triggerbot::Vec3 view   = memory::Read<triggerbot::Vec3>(pawn + schema::C_BaseModelEntity::m_vecViewOffset);
    return { origin.x + view.x, origin.y + view.y, origin.z + view.z };
}

void triggerbot::execute()
{
    dbg_crosshair_index = 0;
    dbg_target_pawn_idx = -1;
    dbg_enemy_health    = -1;
    dbg_life_state      = 0xFF;
    dbg_enemy_team      = 0;
    dbg_local_team      = 0;
    dbg_fired           = false;
    dbg_enemies_seen    = 0;
    dbg_best_dot        = -1.0f;
    dbg_best_distance   = 0.0f;
    dbg_ctrl_found      = 0;
    dbg_pawn_found      = 0;
    dbg_cross_team      = -1;
    dbg_cross_hp        = -1;
    dbg_cross_ptr       = 0;
    dbg_probe_handle_a  = 0;
    dbg_probe_handle_b  = 0;
    dbg_probe_idx_a     = -1;
    dbg_probe_idx_b     = -1;
    dbg_probe_ptr_a     = 0;
    dbg_probe_ptr_b     = 0;
    dbg_probe_ctrl_idx  = -1;

    uintptr_t local_pawn = memory::Read<uintptr_t>(module_base + off::dwLocalPlayerPawn);
    if (!local_pawn)
        return;

    BYTE local_team = memory::Read<BYTE>(local_pawn + schema::C_BaseEntity::m_iTeamNum);
    dbg_local_team = local_team;

    uintptr_t entity_list = memory::Read<uintptr_t>(module_base + off::dwEntityList);
    if (!entity_list)
        return;

    Vec3 eye_pos = GetEyePos(local_pawn);
    QAngle view  = memory::Read<QAngle>(local_pawn + schema::C_CSPlayerPawn::m_angEyeAngles);
    Vec3 view_dir = AnglesToVector(view);

    int crosshair_index = memory::Read<int>(local_pawn + schema::C_CSPlayerPawn::m_iIDEntIndex);
    dbg_crosshair_index = crosshair_index;

    // Fast path: trust the engine's crosshair index. If it resolves to an alive enemy pawn,
    // shoot directly — this is what CS2 itself reports as "in the crosshair".
    if (crosshair_index > 0)
    {
        uintptr_t cross = LookupEntity(entity_list, crosshair_index);
        dbg_cross_ptr = cross;
        if (cross && cross != local_pawn)
        {
            BYTE team = memory::Read<BYTE>(cross + schema::C_BaseEntity::m_iTeamNum);
            int  hp   = memory::Read<int> (cross + schema::C_BaseEntity::m_iHealth);
            BYTE life = memory::Read<BYTE>(cross + schema::C_BaseEntity::m_lifeState);
            dbg_cross_team = team;
            dbg_cross_hp   = hp;

            if ((team == 2 || team == 3) && team != local_team && life == 0 && hp > 0)
            {
                dbg_target_pawn_idx = crosshair_index;
                dbg_enemy_team      = team;
                dbg_enemy_health    = hp;
                dbg_life_state      = life;
                dbg_best_dot        = 1.0f;
                dbg_best_distance   = 0.0f;

                if (DoShoot()) {
                    dbg_fired = true;
                    dbg_fire_count++;
                }
                return;
            }
        }
    }

    uintptr_t best_pawn   = 0;
    int       best_idx    = -1;
    float     best_dot    = aim_cos_threshold; // must beat this to fire
    float     best_dist   = 0.0f;
    BYTE      best_team   = 0;
    int       best_health = 0;
    BYTE      best_life   = 0xFF;

    // Walk the controller slots — these live in chunk 0 / low slots and are reliably
    // resolvable. Each controller holds a handle to its pawn, which is the source of truth
    // even when m_iIDEntIndex points at a stale or non-pawn entity.
    for (int ci = 1; ci <= MAX_CONTROLLERS; ++ci)
    {
        uintptr_t controller = LookupEntity(entity_list, ci);
        if (!controller)
            continue;
        ++dbg_ctrl_found;

        uint32_t handle_a = memory::Read<uint32_t>(controller + schema::CBasePlayerController::m_hPawn);
        uint32_t handle_b = memory::Read<uint32_t>(controller + schema::CCSPlayerController::m_hPlayerPawn);

        // Capture the FIRST controller's handles for diagnostic display.
        if (dbg_probe_ctrl_idx < 0)
        {
            dbg_probe_ctrl_idx = ci;
            dbg_probe_handle_a = handle_a;
            dbg_probe_handle_b = handle_b;
            dbg_probe_idx_a    = handle_a == 0xFFFFFFFF ? -1 : (int)(handle_a & 0x7FFF);
            dbg_probe_idx_b    = handle_b == 0xFFFFFFFF ? -1 : (int)(handle_b & 0x7FFF);
            if (dbg_probe_idx_a >= 0)
                dbg_probe_ptr_a = LookupEntity(entity_list, dbg_probe_idx_a);
            if (dbg_probe_idx_b >= 0)
                dbg_probe_ptr_b = LookupEntity(entity_list, dbg_probe_idx_b);
        }

        uint32_t pawn_handle = handle_b;
        if (pawn_handle == 0xFFFFFFFF)
            continue;

        int pawn_idx = pawn_handle & 0x7FFF;
        uintptr_t pawn = LookupEntity(entity_list, pawn_idx);
        if (!pawn || pawn == local_pawn)
            continue;
        ++dbg_pawn_found;

        BYTE team = memory::Read<BYTE>(pawn + schema::C_BaseEntity::m_iTeamNum);
        if ((team != 2 && team != 3) || team == local_team)
            continue;

        BYTE life = memory::Read<BYTE>(pawn + schema::C_BaseEntity::m_lifeState);
        int  hp   = memory::Read<int> (pawn + schema::C_BaseEntity::m_iHealth);
        if (life != 0 || hp <= 0)
            continue;

        ++dbg_enemies_seen;

        Vec3 enemy_eye = GetEyePos(pawn);
        Vec3 to_enemy = {
            enemy_eye.x - eye_pos.x,
            enemy_eye.y - eye_pos.y,
            enemy_eye.z - eye_pos.z
        };
        float dist = sqrtf(to_enemy.x * to_enemy.x +
                           to_enemy.y * to_enemy.y +
                           to_enemy.z * to_enemy.z);
        if (dist < 1.0f)
            continue;

        float inv = 1.0f / dist;
        float dot = view_dir.x * to_enemy.x * inv +
                    view_dir.y * to_enemy.y * inv +
                    view_dir.z * to_enemy.z * inv;

        if (dot > best_dot)
        {
            best_dot    = dot;
            best_pawn   = pawn;
            best_idx    = pawn_idx;
            best_dist   = dist;
            best_team   = team;
            best_health = hp;
            best_life   = life;
        }
    }

    if (best_pawn)
    {
        dbg_target_pawn_idx = best_idx;
        dbg_enemy_team      = best_team;
        dbg_enemy_health    = best_health;
        dbg_life_state      = best_life;
        dbg_best_dot        = best_dot;
        dbg_best_distance   = best_dist;

        if (DoShoot()) {
            dbg_fired = true;
            dbg_fire_count++;
        }
    }
}

bool triggerbot::init_yolo(const wchar_t* model_path)
{
    bool ok = g_yolo.Init(model_path);
    dbg_yolo_ready = ok;
    return ok;
}

void triggerbot::execute_yolo()
{
    dbg_fired              = false;
    dbg_yolo_detections    = 0;
    dbg_yolo_in_crosshair  = false;
    dbg_yolo_best_conf     = 0.0f;
    dbg_yolo_best_dist_px  = -1.0f;
    dbg_yolo_screen_boxes.clear();

    if (!g_yolo.Initialized())
        return;

    const int sw    = GetSystemMetrics(SM_CXSCREEN);
    const int sh    = GetSystemMetrics(SM_CYSCREEN);
    const int s     = yolo_capture_size;
    const int cap_x = (sw - s) / 2;
    const int cap_y = (sh - s) / 2;

    static std::vector<uint8_t> bgra;
    if (!capture::BitBltRegion(cap_x, cap_y, s, s, bgra))
        return;

    std::vector<yolo::Detection> dets;

    auto t0 = std::chrono::high_resolution_clock::now();
    bool ok = g_yolo.Detect(bgra.data(), s, s, dets);
    auto t1 = std::chrono::high_resolution_clock::now();
    dbg_yolo_inference_ms = std::chrono::duration<float, std::milli>(t1 - t0).count();

    if (!ok)
        return;

    dbg_yolo_detections = static_cast<int>(dets.size());

    // Build screen-space boxes for the overlay renderer.
    for (const auto& d : dets)
    {
        Box b;
        b.x1    = cap_x + d.x - d.w * 0.5f;
        b.y1    = cap_y + d.y - d.h * 0.5f;
        b.x2    = cap_x + d.x + d.w * 0.5f;
        b.y2    = cap_y + d.y + d.h * 0.5f;
        b.conf  = d.confidence;
        b.is_hit = false;
        dbg_yolo_screen_boxes.push_back(b);
    }

    const float cx = s * 0.5f;
    const float cy = s * 0.5f;

    const yolo::Detection* hit      = nullptr;
    float                  hit_dist = 1e9f;

    for (const auto& d : dets)
    {
        float x1 = d.x - d.w * 0.5f, y1 = d.y - d.h * 0.5f;
        float x2 = d.x + d.w * 0.5f, y2 = d.y + d.h * 0.5f;

        float dx   = d.x - cx, dy = d.y - cy;
        float dist = sqrtf(dx*dx + dy*dy);
        if (dist < hit_dist)
        {
            hit_dist = dist;
            dbg_yolo_best_conf    = d.confidence;
            dbg_yolo_best_dist_px = dist;
        }

        if (cx >= x1 && cx <= x2 && cy >= y1 && cy <= y2)
        {
            if (!hit)
            {
                hit = &d;
            }
            else
            {
                float hdx = hit->x - cx, hdy = hit->y - cy;
                if (dist * dist < hdx * hdx + hdy * hdy)
                    hit = &d;
            }
        }
    }

    if (hit)
    {
        // Mark the matching box so the overlay can colour it differently.
        int hit_idx = static_cast<int>(hit - dets.data());
        if (hit_idx >= 0 && hit_idx < static_cast<int>(dbg_yolo_screen_boxes.size()))
            dbg_yolo_screen_boxes[hit_idx].is_hit = true;

        dbg_yolo_in_crosshair = true;
        if (DoShoot()) {
            dbg_fired = true;
            dbg_fire_count++;
        }
    }
}
