// EcoBattery: on battery, puts background programs in Windows efficiency mode (EcoQoS).
// Plugged in, it does nothing. Event driven: no polling.
// Build: gcc -Os -s -Wall -mwindows -municode EcoBattery.c -o EcoBattery.exe
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <tlhelp32.h>
#include <wchar.h>

#define MAXP 2048 // shortcut: processes past this number are ignored, raise it if a PC ever runs more
#define NAME L"EcoBattery"

// Programs we slowed. The open handle keeps Windows from reusing the pid.
static struct { DWORD pid; HANDLE h; } slowed[MAXP];
static int count;
static struct { DWORD pid, parent; BOOL never, front; } list[MAXP];
static HWINEVENTHOOK hook;
static HWND window;
static BOOL force;
static int tries;

// The desktop, input and sound must always react at full speed.
static const WCHAR *never[] = {
    L"explorer.exe", L"dwm.exe", L"sihost.exe", L"ctfmon.exe", L"TextInputHost.exe", L"ShellHost.exe",
    L"ShellExperienceHost.exe", L"StartMenuExperienceHost.exe", L"SearchHost.exe", L"ApplicationFrameHost.exe",
    L"audiodg.exe", L"svchost.exe", L"csrss.exe", L"winlogon.exe", L"fontdrvhost.exe", L"Taskmgr.exe",
};

static BOOL setEco(HANDLE h, BOOL on)
{
    PROCESS_POWER_THROTTLING_STATE s = { PROCESS_POWER_THROTTLING_CURRENT_VERSION };
    if (on) s.ControlMask = s.StateMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
    return SetProcessInformation(h, ProcessPowerThrottling, &s, sizeof s); // both masks 0 = Windows decides
}

// Some programs choose their own efficiency mode: leave those alone.
static BOOL managesItself(HANDLE h)
{
    PROCESS_POWER_THROTTLING_STATE s = { PROCESS_POWER_THROTTLING_CURRENT_VERSION };
    return GetProcessInformation(h, ProcessPowerThrottling, &s, sizeof s)
        && (s.ControlMask & PROCESS_POWER_THROTTLING_EXECUTION_SPEED);
}

static void release(int i)
{
    setEco(slowed[i].h, FALSE);
    CloseHandle(slowed[i].h);
    slowed[i] = slowed[--count];
}

static int find(DWORD pid, int n)
{
    for (int i = 0; i < n; i++) if (list[i].pid == pid) return i;
    return -1;
}

// The program in front, or one started by it (a compiler started from the terminal in front).
static BOOL inFront(int i, int n, BOOL children)
{
    for (int depth = 0; i >= 0 && depth < 32; depth++) {
        if (list[i].front) return TRUE;
        if (!children) return FALSE;
        i = find(list[i].parent, n);
    }
    return FALSE;
}

// Store apps sit inside a window of ApplicationFrameHost: find the real owner.
static BOOL CALLBACK otherOwner(HWND w, LPARAM out)
{
    DWORD pid, *fg = (DWORD *)out;
    GetWindowThreadProcessId(w, &pid);
    if (pid == *fg) return TRUE;
    *fg = pid;
    return FALSE;
}

static void sweep(void)
{
    DWORD fg = 0;
    HWND w = GetForegroundWindow();
    if (!w || !GetWindowThreadProcessId(w, &fg)) return;

    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (s == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W p = { .dwSize = sizeof p };
    WCHAR front[MAX_PATH] = L"";
    for (int pass = 0; pass < 2; pass++) {
        for (BOOL ok = Process32FirstW(s, &p); ok; ok = Process32NextW(s, &p))
            if (p.th32ProcessID == fg) { wcscpy(front, p.szExeFile); break; }
        if (_wcsicmp(front, L"ApplicationFrameHost.exe")) break;
        EnumChildWindows(w, otherOwner, (LPARAM)&fg);
    }
    // Unknown program in front, or a Store app that is still opening: look again soon instead of slowing it.
    if (!*front || !_wcsicmp(front, L"ApplicationFrameHost.exe")) {
        CloseHandle(s);
        if (tries++ < 5) SetTimer(window, 1, 300, NULL);
        return;
    }
    int n = 0;
    for (BOOL ok = Process32FirstW(s, &p); ok && n < MAXP; ok = Process32NextW(s, &p), n++) {
        list[n].pid = p.th32ProcessID;
        list[n].parent = p.th32ParentProcessID;
        list[n].front = !_wcsicmp(p.szExeFile, front); // by name: browsers use many processes
        list[n].never = FALSE;
        for (size_t k = 0; k < ARRAYSIZE(never); k++) if (!_wcsicmp(p.szExeFile, never[k])) list[n].never = TRUE;
    }
    CloseHandle(s);

    // Almost everything is a child of Explorer, so its children don't count as "in front".
    BOOL children = _wcsicmp(front, L"explorer.exe") != 0;
    for (int i = count - 1; i >= 0; i--) {
        int k = find(slowed[i].pid, n);
        if (k < 0 || WaitForSingleObject(slowed[i].h, 0) == WAIT_OBJECT_0 || inFront(k, n, children)) release(i);
    }
    for (int i = 0; i < n && count < MAXP; i++) {
        BOOL known = list[i].never || list[i].pid == GetCurrentProcessId();
        for (int k = 0; k < count && !known; k++) known = slowed[k].pid == list[i].pid;
        if (known || inFront(i, n, children)) continue;
        HANDLE h = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, list[i].pid);
        if (!h) continue; // system or administrator program: not ours to touch
        if (!managesItself(h) && setEco(h, TRUE)) { slowed[count].pid = list[i].pid; slowed[count++].h = h; }
        else CloseHandle(h);
    }
}

// Short wait: groups quick window switches and lets Store apps finish opening.
static void CALLBACK frontChanged(HWINEVENTHOOK a, DWORD b, HWND c, LONG d, LONG e, DWORD f, DWORD g)
{
    tries = 0;
    SetTimer(window, 1, 200, NULL);
}

static void update(BOOL quit)
{
    SYSTEM_POWER_STATUS s;
    BOOL on = !quit && (force || (GetSystemPowerStatus(&s) && s.ACLineStatus == 0));
    if (on && !hook) {
        hook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, NULL, frontChanged, 0, 0, WINEVENT_OUTOFCONTEXT);
        if (hook) sweep(); // without the hook nothing would be put back later
    } else if (!on && hook) {
        UnhookWinEvent(hook);
        hook = NULL;
        KillTimer(window, 1);
        while (count) release(count - 1);
    }
}

static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b)
{
    switch (m) {
    case WM_POWERBROADCAST: if (a == PBT_APMPOWERSTATUSCHANGE || a == PBT_APMRESUMEAUTOMATIC) update(FALSE); return TRUE;
    case WM_TIMER: KillTimer(w, 1); if (hook) sweep(); return 0;
    case WM_DESTROY: update(TRUE); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(w, m, a, b);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE b, PWSTR args, int d)
{
    HWND old = FindWindowW(NAME, NULL);
    if (wcsstr(args, L"--stop")) { if (old) SendMessageW(old, WM_CLOSE, 0, 0); return 0; }
    if (old) return 0;
    force = wcsstr(args, L"--force") != NULL; // act as if on battery, for the test

    WNDCLASSW c = { .lpfnWndProc = proc, .hInstance = inst, .lpszClassName = NAME };
    RegisterClassW(&c);
    // A normal window that is never shown: message-only windows don't get power broadcasts.
    window = CreateWindowW(NAME, NAME, 0, 0, 0, 0, 0, NULL, NULL, inst, NULL);
    if (!window) return 1;
    setEco(GetCurrentProcess(), TRUE);
    update(FALSE);
    for (MSG m; GetMessageW(&m, NULL, 0, 0) > 0;) DispatchMessageW(&m);
    return 0;
}
