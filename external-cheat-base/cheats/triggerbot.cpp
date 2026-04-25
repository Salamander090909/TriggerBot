#include "triggerbot.h"

namespace off = cs2_dumper::offsets::client_dll;
namespace schema = cs2_dumper::schemas::client_dll;

static constexpr ptrdiff_t CHUNK_OFFSET = 0x10;

static void DoShoot()
{
    INPUT inputs[2] = {};

    inputs[0].type       = INPUT_MOUSE;
    inputs[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;

    inputs[1].type       = INPUT_MOUSE;
    inputs[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;

    SendInput(2, inputs, sizeof(INPUT));
}

void triggerbot::execute()
{
    dbg_crosshair_index = 0;
    dbg_enemy_health    = -1;
    dbg_life_state      = 0xFF;
    dbg_fired           = false;
    dbg_entity_ptr      = 0;
    dbg_list_entry      = 0;
    dbg_pawn_index      = -1;

    uintptr_t local_pawn = memory::Read<uintptr_t>(module_base + off::dwLocalPlayerPawn);
    if (!local_pawn)
        return;

    BYTE local_team = memory::Read<BYTE>(local_pawn + schema::C_BaseEntity::m_iTeamNum);
    dbg_local_team = local_team;

    uintptr_t entity_list = memory::Read<uintptr_t>(module_base + off::dwEntityList);
    if (!entity_list)
        return;

    int crosshair_index = memory::Read<int>(local_pawn + schema::C_CSPlayerPawn::m_iIDEntIndex);
    dbg_crosshair_index = crosshair_index;
    if (crosshair_index < 1)
        return;

    int chunk = crosshair_index >> 9;
    int slot  = crosshair_index & 0x1FF;

    uintptr_t chunk_desc = memory::Read<uintptr_t>(entity_list + 0x8 * chunk + CHUNK_OFFSET);
    dbg_list_entry = chunk_desc;
    if (!chunk_desc)
        return;

    // CEntityIdentity is at chunk_desc + 0x78 * slot
    // Actual pawn pointer is at CEntityIdentity + 0x10
    uintptr_t identity = chunk_desc + 0x78 * slot;
    uintptr_t pawn     = memory::Read<uintptr_t>(identity + 0x10);
    dbg_entity_ptr = pawn;
    if (!pawn)
        return;

    BYTE  enemy_team   = memory::Read<BYTE>(pawn + schema::C_BaseEntity::m_iTeamNum);
    int   enemy_health = memory::Read<int> (pawn + schema::C_BaseEntity::m_iHealth);
    BYTE  life_state   = memory::Read<BYTE>(pawn + schema::C_BaseEntity::m_lifeState);

    dbg_enemy_team   = enemy_team;
    dbg_enemy_health = enemy_health;
    dbg_life_state   = life_state;

    if (enemy_team == local_team)
        return;

    if (life_state != 0 || enemy_health <= 0)
        return;

    DoShoot();
    dbg_fired = true;
    dbg_fire_count++;

    Sleep(10);
}
