# Checks the real effect on a harmless background process (a hidden ping). Takes a few seconds.
$exe = "$PSScriptRoot\EcoBattery.exe"
Add-Type -Namespace Eco -Name Api -MemberDefinition @'
[StructLayout(LayoutKind.Sequential)] public struct State { public uint Version, Control, Mask; }
[DllImport("kernel32.dll")] static extern IntPtr OpenProcess(uint access, bool inherit, int pid);
[DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
[DllImport("kernel32.dll")] static extern bool GetProcessInformation(IntPtr h, int kind, ref State s, int size);
public static string Read(int pid) {
    IntPtr h = OpenProcess(0x1000, false, pid);
    if (h == IntPtr.Zero) return "no access";
    State s = new State { Version = 1 };
    bool ok = GetProcessInformation(h, 4, ref s, 12);
    CloseHandle(h);
    return !ok ? "unreadable" : (s.Control & s.Mask & 1) == 1 ? "eco" : "normal";
}
'@
Add-Type -Namespace Eco -Name Win -MemberDefinition @'
[DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
[DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr w, out int pid);
public static int Front() { int p; GetWindowThreadProcessId(GetForegroundWindow(), out p); return p; }
'@

$failed = 0
function Assert-State($what, $processId, $want) {
    $got = [Eco.Api]::Read($processId)
    $ok = $got -eq $want
    if (-not $ok) { $script:failed++ }
    "$(if ($ok) { 'ok  ' } else { 'FAIL' }) $what`: $got"
}

function Get-Eco { Get-Process | Where-Object { [Eco.Api]::Read($_.Id) -eq 'eco' } | ForEach-Object Id }

& $exe --stop
Start-Sleep -Milliseconds 300
# Started through WMI so that it is not a child of the terminal, which may be the program in front.
$hidden = New-CimInstance -ClassName Win32_ProcessStartup -ClientOnly -Property @{ ShowWindow = [uint16]0 }
$ping = (Invoke-CimMethod Win32_Process -MethodName Create -Arguments @{ CommandLine = 'ping.exe -n 40 127.0.0.1'; ProcessStartupInformation = $hidden }).ProcessId
try {
    Assert-State 'background program before' $ping 'normal'
    $before = Get-Eco
    Start-Process $exe -ArgumentList '--force'
    Start-Sleep 2
    Assert-State 'background program on battery' $ping 'eco'
    $child = Start-Process ping.exe -ArgumentList '-n 40 127.0.0.1' -WindowStyle Hidden -PassThru
    $front = Get-Process -Id ([Eco.Win]::Front())
    "info program in front ($($front.Name)): $([Eco.Api]::Read($front.Id))"
    Assert-State 'explorer on battery' (Get-Process explorer)[0].Id 'normal'
    # Open a small window: the program that was in front must slow down, then speed up again.
    $char = Start-Process charmap.exe -PassThru
    Start-Sleep 2
    if ([Eco.Win]::Front() -eq $char.Id -and [Eco.Api]::Read($front.Id) -ne 'no access') {
        Assert-State 'new program in front' $char.Id 'normal'
        Assert-State "previous program ($($front.Name))" $front.Id 'eco'
        Stop-Process $char; Start-Sleep 2
        if ([Eco.Win]::Front() -eq $front.Id) {
            Assert-State "back in front ($($front.Name))" $front.Id 'normal'
            if ($front.Name -eq 'WindowsTerminal') { Assert-State 'program started from it' $child.Id 'normal' }
        } else { 'skip back in front: another window took the focus' }
    } else { 'skip window switch: the test window could not come to the front' }
    $e = Get-Process EcoBattery
    "info memory: $([math]::Round($e.PrivateMemorySize64/1MB,1)) MB private, $([math]::Round($e.WorkingSet64/1MB,1)) MB in RAM, CPU $($e.TotalProcessorTime.TotalMilliseconds) ms"
    "info programs in eco: $(@(Get-Eco).Count)"
    & $exe --stop
    Start-Sleep 1
    Assert-State 'background program after stop' $ping 'normal'
    $left = @(Get-Eco | Where-Object { $_ -notin $before })
    if ($left) { $failed++ }
    "$(if ($left) { 'FAIL' } else { 'ok  ' }) programs left in eco: $($left.Count)"
    if ((Get-CimInstance Win32_Battery).BatteryStatus -ne 1) {
        Start-Process $exe
        Start-Sleep 2
        Assert-State 'background program when plugged in' $ping 'normal'
    }
    "info still running: $(@(Get-Process EcoBattery -ErrorAction SilentlyContinue).Count)"
} finally {
    & $exe --stop
    Stop-Process -Id (@($ping, $child.Id, $char.Id) | Where-Object { $_ }) -Force -ErrorAction SilentlyContinue
}
exit $failed
