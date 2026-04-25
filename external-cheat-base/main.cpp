#include "cheats/triggerbot.h"
#include <cstdio>
#include <cstring>

static HANDLE hConsole = nullptr;

static void SetColor(WORD attr)
{
    SetConsoleTextAttribute(hConsole, attr);
}

static void PrintStatus()
{
    COORD pos = { 0, 0 };
    SetConsoleCursorPosition(hConsole, pos);

    bool procFound   = triggerbot::procID != 0;
    bool moduleFound = triggerbot::module_base != 0;
    bool ready       = procFound && moduleFound;

    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
    printf("=== TriggerBot Debug ===\n\n");

    printf("CS2 process : ");
    if (procFound) { SetColor(FOREGROUND_GREEN | FOREGROUND_INTENSITY); printf("FOUND    \n"); }
    else           { SetColor(FOREGROUND_RED   | FOREGROUND_INTENSITY); printf("NOT FOUND\n"); }

    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    printf("client.dll  : ");
    if (moduleFound) { SetColor(FOREGROUND_GREEN | FOREGROUND_INTENSITY); printf("FOUND    \n"); }
    else             { SetColor(FOREGROUND_RED   | FOREGROUND_INTENSITY); printf("NOT FOUND\n"); }

    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    printf("\nTriggerbot  : ");
    if (ready) { SetColor(FOREGROUND_GREEN | FOREGROUND_INTENSITY); printf("RUNNING  \n"); }
    else       { SetColor(FOREGROUND_RED   | FOREGROUND_INTENSITY); printf("WAITING  \n"); }

    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
    printf("\n--- Crosshair target ---\n");
    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);

    printf("Entity index: ");
    if (triggerbot::dbg_crosshair_index > 0) {
        SetColor(FOREGROUND_GREEN | FOREGROUND_INTENSITY);
        printf("%d      \n", triggerbot::dbg_crosshair_index);
    } else {
        SetColor(FOREGROUND_RED | FOREGROUND_INTENSITY);
        printf("none (aim at enemy)\n");
    }

    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    printf("List entry  : ");
    if (triggerbot::dbg_list_entry) {
        SetColor(FOREGROUND_GREEN | FOREGROUND_INTENSITY);
        printf("0x%llX      \n", triggerbot::dbg_list_entry);
    } else {
        SetColor(FOREGROUND_RED | FOREGROUND_INTENSITY);
        printf("NULL        \n");
    }

    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    printf("Pawn index  : ");
    if (triggerbot::dbg_pawn_index >= 0) {
        SetColor(FOREGROUND_GREEN | FOREGROUND_INTENSITY);
        printf("%d      \n", triggerbot::dbg_pawn_index);
    } else {
        SetColor(FOREGROUND_RED | FOREGROUND_INTENSITY);
        printf("--      \n");
    }

    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    printf("Entity ptr  : ");
    if (triggerbot::dbg_entity_ptr) {
        SetColor(FOREGROUND_GREEN | FOREGROUND_INTENSITY);
        printf("0x%llX      \n", triggerbot::dbg_entity_ptr);
    } else {
        SetColor(FOREGROUND_RED | FOREGROUND_INTENSITY);
        printf("NULL        \n");
    }

    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    printf("Local team  : %d      \n", triggerbot::dbg_local_team);
    printf("Enemy team  : ");
    if (triggerbot::dbg_enemy_health >= 0) {
        printf("%d      \n", triggerbot::dbg_enemy_team);
        printf("Enemy HP    : ");
        if (triggerbot::dbg_enemy_health > 0) { SetColor(FOREGROUND_GREEN | FOREGROUND_INTENSITY); }
        else                                   { SetColor(FOREGROUND_RED   | FOREGROUND_INTENSITY); }
        printf("%d      \n", triggerbot::dbg_enemy_health);
        SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
        printf("Life state  : ");
        if (triggerbot::dbg_life_state == 0) { SetColor(FOREGROUND_GREEN | FOREGROUND_INTENSITY); printf("ALIVE (%d)      \n", triggerbot::dbg_life_state); }
        else                                 { SetColor(FOREGROUND_RED   | FOREGROUND_INTENSITY); printf("DEAD  (%d)      \n", triggerbot::dbg_life_state); }
    } else {
        printf("--      \n");
        printf("Enemy HP    : --      \n");
        SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
        printf("Life state  : --      \n");
    }

    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
    printf("\n--- Actions ---\n");
    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    printf("Last shot   : ");
    if (triggerbot::dbg_fired) { SetColor(FOREGROUND_GREEN | FOREGROUND_INTENSITY); printf("FIRED  \n"); }
    else                       { SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE); printf("--     \n"); }
    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    printf("Total shots : %d      \n", triggerbot::dbg_fire_count);

    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
    printf("\nPress F9 to exit.\n");
    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
    LPSTR lpCmdLine, int nCmdShow)
{
    AllocConsole();
    freopen_s((FILE**)stdout, "CONOUT$", "w", stdout);
    hConsole = GetStdHandle(STD_OUTPUT_HANDLE);

    CONSOLE_CURSOR_INFO ci = { 1, FALSE };
    SetConsoleCursorInfo(hConsole, &ci);
    SetConsoleTitleA("TriggerBot");

    triggerbot::procID    = memory::GetProcID(L"cs2.exe");
    triggerbot::module_base = memory::GetModuleBaseAddress(triggerbot::procID, L"client.dll");

    PrintStatus();

    int ui_tick = 0;
    while (!GetAsyncKeyState(VK_F9))
    {
        if (!triggerbot::procID || !triggerbot::module_base)
        {
            triggerbot::procID      = memory::GetProcID(L"cs2.exe");
            triggerbot::module_base = memory::GetModuleBaseAddress(triggerbot::procID, L"client.dll");
            PrintStatus();
            Sleep(1000);
            continue;
        }

        triggerbot::execute();

        if (++ui_tick >= 10)  // oppdater UI hvert ~100ms
        {
            PrintStatus();
            ui_tick = 0;
        }
    }

    FreeConsole();
    return 0;
}