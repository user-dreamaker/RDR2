@echo off
setlocal DisableDelayedExpansion
if not defined DREAMAKER_BUILD_MAXIMIZED (
    set "DREAMAKER_BUILD_MAXIMIZED=1"
    start "Dreamaker-Mod - Build" /max "%ComSpec%" /d /s /c ""%~f0" %*"
    exit /b
)
title Dreamaker-Mod - Build
pushd "%~dp0" || exit /b 1

set "DREAMAKER_ROOT=%CD%"
set "BUILD_TMP="
set "BUILD_OWNED="
set "ZIG="
set "ZIG_REL="

for %%F in (script.cpp script.h inc.h inc\main.h inc\types.h inc\natives.h inc\enums.h inc\nativeCaller.h lib\ScriptHookRDR2.lib) do (
    if not exist "%%F" (
        echo Missing project file: %%F
        goto fail
    )
)
set "BUILD_TMP=%TEMP%\dreamaker-rdr2-%RANDOM%-%RANDOM%"
if exist "%BUILD_TMP%" goto setup_fail
mkdir "%BUILD_TMP%" || goto setup_fail
set "BUILD_OWNED=1"
set "ZIG_LOCAL_CACHE_DIR=%BUILD_TMP%\cache"
set "SOURCE_DATE_EPOCH=0"

set "DREAMAKER_BUILD_SCRIPT=%~f0"
powershell.exe -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; $parts=[regex]::Split([IO.File]::ReadAllText($env:DREAMAKER_BUILD_SCRIPT),'(?m)^:__DREAMAKER_ZIG_SETUP_PS__\r?$'); if ($parts.Length -ne 2) { throw 'Could not read the embedded Zig setup script.' }; & ([scriptblock]::Create($parts[1]))"
if errorlevel 1 goto setup_fail
if not exist "%BUILD_TMP%\zig-path.txt" goto setup_fail
set /p "ZIG_REL="<"%BUILD_TMP%\zig-path.txt"
if not defined ZIG_REL goto setup_fail
set "ZIG=%DREAMAKER_ROOT%\%ZIG_REL%"
if not exist "%ZIG%" goto setup_fail

powershell.exe -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; $match=[regex]::Match([IO.File]::ReadAllText($env:DREAMAKER_BUILD_SCRIPT),'(?ms)^:__DREAMAKER_ZIG_BUILD_PS__\r?\n(.*?)^:__DREAMAKER_ZIG_BUILD_PS_END__\r?$'); if (-not $match.Success) { throw 'Could not read the embedded Zig build script.' }; & ([scriptblock]::Create($match.Groups[1].Value))"
if errorlevel 1 goto fail
if not exist "%BUILD_TMP%\Dreamaker-Mod.asi" (
    echo ERROR: The compiler did not create Dreamaker-Mod.asi.
    goto fail
)

powershell.exe -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; $b=[IO.File]::ReadAllBytes((Join-Path $env:BUILD_TMP 'Dreamaker-Mod.asi')); if ($b.Length -lt 256 -or [BitConverter]::ToUInt16($b,0) -ne 23117) { throw 'Invalid DOS header.' }; $pe=[BitConverter]::ToInt32($b,60); if ($pe -lt 64 -or $pe -gt ($b.Length-64) -or [BitConverter]::ToUInt32($b,$pe) -ne 17744 -or [BitConverter]::ToUInt16($b,$pe+4) -ne 34404 -or [BitConverter]::ToUInt16($b,$pe+24) -ne 523 -or ([BitConverter]::ToUInt16($b,$pe+22) -band 8192) -eq 0 -or [BitConverter]::ToUInt32($b,$pe+40) -eq 0) { throw 'Expected a valid Windows x64 DLL.' }"
if errorlevel 1 goto fail
copy /y "%BUILD_TMP%\Dreamaker-Mod.asi" "%CD%\Dreamaker-Mod.asi" >nul
if errorlevel 1 goto fail
if defined BUILD_OWNED rmdir /s /q "%BUILD_TMP%"
echo.
echo Build completed: "%CD%\Dreamaker-Mod.asi"
popd
echo Press any key to continue . . .
pause >nul
exit /b 0

:setup_fail
echo.
echo Failed to set up Zig or the temporary directory.
echo The latest stable Zig version must be available from the official download index.
echo Check your internet connection and https://ziglang.org/download/.
goto fail_common

:fail
echo.
echo Build failed. See the diagnostics above.

:fail_common
if defined BUILD_OWNED if exist "%BUILD_TMP%" echo Build diagnostics preserved in: "%BUILD_TMP%"
echo Existing Zig files and downloads have been preserved.
popd
echo Press any key to continue . . .
pause >nul
exit /b 1

:__DREAMAKER_ZIG_BUILD_PS__
$ErrorActionPreference='Stop'
$cursorHelper=[regex]::Match([IO.File]::ReadAllText($env:DREAMAKER_BUILD_SCRIPT),'(?ms)^# __DREAMAKER_CURSOR_HELPER_BEGIN__\r?\n(.*?)^# __DREAMAKER_CURSOR_HELPER_END__\r?$')
if (-not $cursorHelper.Success) { throw 'Could not read the embedded console cursor helper.' }
. ([scriptblock]::Create($cursorHelper.Groups[1].Value))
$label='Building Dreamaker-Mod.asi...'
$cr=[char]13
$q=[char]34
$tmp=$env:BUILD_TMP
$root=$env:DREAMAKER_ROOT
$src=Join-Path $tmp 'src'
$obj=Join-Path $tmp 'script.obj'
$asi=Join-Path $tmp 'Dreamaker-Mod.asi'
$lib=Join-Path $root 'lib\ScriptHookRDR2.lib'
$frames='|/-\'
$script:spin=0
$animate=-not [Console]::IsOutputRedirected
$pulseWatch=[Diagnostics.Stopwatch]::new()
$logs=New-Object 'System.Collections.Generic.List[string]'
function Quote-Path([string]$path) { return ($q+$path+$q) }
function Show-BuildPulse {
    $n=1+([int][Math]::Floor($pulseWatch.ElapsedMilliseconds/250.0) % 3)
    $dots=('.' * $n).PadRight(3)
    Hide-DreamakerCursor
    [Console]::Write([string]$cr+$label.Substring(0,$label.Length-3)+$dots+' '+$frames[$script:spin])
    Hide-DreamakerCursor
    $script:spin=($script:spin+1) -band 3
}
function Invoke-Zig([string]$arguments,[string]$stage) {
    $stdout=Join-Path $tmp ($stage+'.stdout.log')
    $stderr=Join-Path $tmp ($stage+'.stderr.log')
    $logs.Add($stdout)
    $logs.Add($stderr)
    [IO.File]::WriteAllText((Join-Path $tmp ($stage+'.command.log')),($q+$env:ZIG+$q+' '+$arguments))
    $si=New-Object System.Diagnostics.ProcessStartInfo
    $si.FileName=$env:ZIG
    $si.Arguments=$arguments
    $si.WorkingDirectory=$root
    $si.UseShellExecute=$false
    $si.CreateNoWindow=$true
    $si.RedirectStandardOutput=$true
    $si.RedirectStandardError=$true
    $p=New-Object System.Diagnostics.Process
    $p.StartInfo=$si
    try {
        if (-not $p.Start()) { throw ('Could not start Zig for '+$stage+'.') }
        $outTask=$p.StandardOutput.ReadToEndAsync()
        $errTask=$p.StandardError.ReadToEndAsync()
        while (-not $p.WaitForExit(120)) { if ($animate) { Show-BuildPulse } }
        $p.WaitForExit()
        $code=$p.ExitCode
        $out=$outTask.GetAwaiter().GetResult()
        $err=$errTask.GetAwaiter().GetResult()
        [IO.File]::WriteAllText($stdout,$out)
        [IO.File]::WriteAllText($stderr,$err)
        [IO.File]::WriteAllText((Join-Path $tmp ($stage+'.exit.log')),[string]$code)
        if ($code -ne 0) { throw ('Zig '+$stage+' failed (exit code '+$code+').') }
    } finally { $p.Dispose() }
}
function Prepare-Source {
    [IO.Directory]::CreateDirectory($src) | Out-Null
    foreach ($file in @('script.cpp','script.h','inc.h')) {
        Copy-Item -LiteralPath (Join-Path $root $file) -Destination $src
    }
    Copy-Item -LiteralPath (Join-Path $root 'inc') -Destination $src -Recurse
    $symbols=@{
        addCustomLabel='?addCustomLabel@@YAXPEBD0@Z'
        getCommandFromHash='?getCommandFromHash@@YAPEAX_K@Z'
        getGameVersion='?getGameVersion@@YA?AW4eGameVersion@@XZ'
        getGlobalPtr='?getGlobalPtr@@YAPEA_KH@Z'
        getScriptHandleBaseAddress='?getScriptHandleBaseAddress@@YAPEAEH@Z'
        getStaticPtr='?getStaticPtr@@YAPEA_KPEBDH@Z'
        keyboardHandlerRegister='?keyboardHandlerRegister@@YAXP6AXKGEHHHH@Z@Z'
        keyboardHandlerUnregister='?keyboardHandlerUnregister@@YAXP6AXKGEHHHH@Z@Z'
        nativeCall='?nativeCall@@YAPEA_KXZ'
        nativeInit='?nativeInit@@YAX_K@Z'
        nativePush64='?nativePush64@@YAX_K@Z'
        registerSprite='?registerSprite@@YAXPEBD00@Z'
        scriptCleanup='?scriptCleanup@@YAXPEAUHINSTANCE__@@P6AXXZ@Z'
        scriptRegister='?scriptRegister@@YAXPEAUHINSTANCE__@@P6AXXZ@Z'
        scriptRegisterAdditionalThread='?scriptRegisterAdditionalThread@@YAXPEAUHINSTANCE__@@P6AXXZ@Z'
        scriptUnregister='?scriptUnregister@@YAXPEAUHINSTANCE__@@@Z'
        scriptWait='?scriptWait@@YAXK@Z'
        switchLabel='?switchLabel@@YAXPEBD0@Z'
        worldGetAllBlips='?worldGetAllBlips@@YAHPEAHH@Z'
        worldGetAllDoors='?worldGetAllDoors@@YAHPEAHH@Z'
        worldGetAllObjects='?worldGetAllObjects@@YAHPEAHH@Z'
        worldGetAllPeds='?worldGetAllPeds@@YAHPEAHH@Z'
        worldGetAllPickups='?worldGetAllPickups@@YAHPEAHH@Z'
        worldGetAllVehicles='?worldGetAllVehicles@@YAHPEAHH@Z'
    }
    $archive=[Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($lib))
    $seen=@{}
    $encoding=[Text.Encoding]::GetEncoding(1252)
    foreach ($file in @('inc\main.h','inc.h')) {
        $path=Join-Path $src $file
        $text=$encoding.GetString([IO.File]::ReadAllBytes($path))
        foreach ($name in $symbols.Keys) {
            $pattern='(?m)^(?<decl>(?:IMPORT|DLL_IMPORT)[ \t]+[^;\r\n]*?\b'+[regex]::Escape($name)+'\([^;\r\n]*\))[ \t]*;'
            if ($name -eq 'scriptUnregister') {
                $pattern='(?m)^(?<decl>IMPORT[ \t]+void[ \t]+scriptUnregister\(HMODULE[ \t]+module\))[ \t]*;'
            }
            $matchesFound=[regex]::Matches($text,$pattern)
            if ($matchesFound.Count -eq 0) { continue }
            if ($matchesFound.Count -ne 1 -or $seen.ContainsKey($name)) { throw ('Ambiguous SDK declaration: '+$name) }
            $symbol=[string]$symbols[$name]
            if (-not $archive.Contains($symbol+[char]0)) { throw ('ScriptHookRDR2.lib is missing SDK symbol: '+$symbol) }
            $m=$matchesFound[0]
            $replacement=$m.Groups['decl'].Value+' __asm__("'+$symbol+'");'
            $text=$text.Substring(0,$m.Index)+$replacement+$text.Substring($m.Index+$m.Length)
            $seen[$name]=$true
        }
        [IO.File]::WriteAllBytes($path,$encoding.GetBytes($text))
    }
    if ($seen.Count -ne $symbols.Count) { throw 'The SDK headers do not match the expected ScriptHookRDR2 declarations.' }
    $types=Join-Path $src 'inc\types.h'
    $text=$encoding.GetString([IO.File]::ReadAllBytes($types))
    $old='#define ALIGN8 __declspec(align(8))'
    if (-not $text.Contains($old)) { throw 'ALIGN8 declaration not found in inc\types.h.' }
    [IO.File]::WriteAllBytes($types,$encoding.GetBytes($text.Replace($old,'#define ALIGN8 alignas(8)')))
    $cpp=Join-Path $src 'script.cpp'
    $code=$encoding.GetString([IO.File]::ReadAllBytes($cpp))
    function Replace-SehBlock([string]$pattern,[string]$replacement) {
        $found=[regex]::Matches($script:sehSource,$pattern)
        if ($found.Count -ne 1) { throw ('SEH source block mismatch: '+$pattern) }
        $match=$found[0]
        $script:sehSource=$script:sehSource.Substring(0,$match.Index)+$replacement+$script:sehSource.Substring($match.Index+$match.Length)
    }
    $script:sehSource=$code
    Replace-SehBlock '__try\s+\{\s+return\s+InterlockedCompareExchange64\(reinterpret_cast<volatile\s+LONG64\s+\*>\(address\),\s+desired,\s+current\)\s+==\s+current;\s+\}\s+__except\s+\(EXCEPTION_EXECUTE_HANDLER\)\s+\{\s+return\s+false;\s+\}' @'
return DreamakerSehValue<bool>([&]() -> bool {
		return InterlockedCompareExchange64(reinterpret_cast<volatile LONG64 *>(address),
			desired, current) == current;
	}, false);
'@
    Replace-SehBlock '__try\s+\{\s+out\s+=\s+\*p;\s+\}\s+__except\s+\(1\)\s+\{\s+return\s+false;\s+\}' @'
if (!DreamakerSehRun([&] { out = *p; })) { return false; }
'@
    Replace-SehBlock '__try\s+\{\s+\*\(volatile\s+uint32_t\s+\*\)p\s+=\s+v;\s+\}\s+__except\s+\(1\)\s+\{\s+return\s+false;\s+\}' @'
if (!DreamakerSehRun([&] { *(volatile uint32_t *)p = v; })) { return false; }
'@
    Replace-SehBlock '__try\s+\{\s+\*\(volatile\s+uint64_t\s+\*\)p\s+=\s+v;\s+\}\s+__except\s+\(1\)\s+\{\s+return\s+false;\s+\}' @'
if (!DreamakerSehRun([&] { *(volatile uint64_t *)p = v; })) { return false; }
'@
    Replace-SehBlock '__try\s+\{\s+RetireDonorActiveHorseImpl\(\);\s+\}\s+__except\s+\(EXCEPTION_EXECUTE_HANDLER\)\s+\{\s+\}' @'
(void)DreamakerSehRun([&] { RetireDonorActiveHorseImpl(); });
'@
    Replace-SehBlock '__try\s+\{\s+RetireMappedDonorPedsImpl\(\);\s+\}\s+__except\s+\(EXCEPTION_EXECUTE_HANDLER\)\s+\{\s+\}' @'
(void)DreamakerSehRun([&] { RetireMappedDonorPedsImpl(); });
'@
    Replace-SehBlock '__try\s+\{\s+return\s+worldGetAllPeds\(arr,\s+n\);\s+\}\s+__except\s+\(EXCEPTION_EXECUTE_HANDLER\)\s+\{\s+g_worldPedsBroken\s+=\s+true;\s+return\s+0;\s+\}' @'
int result = 0;
	if (!DreamakerSehRun([&] { result = worldGetAllPeds(arr, n); })) { g_worldPedsBroken = true; return 0; }
	return result;
'@
    Replace-SehBlock '__try\s+\{\s+ApplyStableHud\(inMenu\);\s+\}\s+__except\s+\(EXCEPTION_EXECUTE_HANDLER\)\s+\{\s+g_hud\s+=\s+false;\s+\}' @'
if (!DreamakerSehRun([&] { ApplyStableHud(inMenu); })) {
		g_hud = false;
	}
'@
    Replace-SehBlock '__try\s+\{\s+uint8_t\s+\*prog\s+=\s+\(uint8_t\s+\*\)getProgram\(hash\);\s+if\s+\(!prog\)\s+return\s+ST_NOT_LOADED;\s+uint8_t\s+\*\*pages\s+=\s+\*\(uint8_t\s+\*\*\*\)\(prog\s+\+\s+0x10\);\s+uint32_t\s+size\s+=\s+\*\(uint32_t\s+\*\)\(prog\s+\+\s+0x1C\);\s+if\s+\(!pages\s+\|\|\s+size\s+<\s+0x1000\s+\|\|\s+size\s+>\s+0x4000000\)\s+return\s+ST_MISMATCH;\s+uint8_t\s+\*dst\s+=\s+FindPatchSite\(pages,\s+size\);\s+if\s+\(!dst\)\s+return\s+ST_MISMATCH;\s+if\s+\(memcmp\(dst,\s+kPatch,\s+sizeof\(kPatch\)\)\s+==\s+0\)\s+return\s+ST_ALREADY;\s+DWORD\s+oldProt\s+=\s+0,\s+tmp\s+=\s+0;\s+if\s+\(!VirtualProtect\(dst,\s+sizeof\(kPatch\),\s+PAGE_EXECUTE_READWRITE,\s+\&oldProt\)\)\s+return\s+ST_WRITE_FAIL;\s+memcpy\(dst,\s+kPatch,\s+sizeof\(kPatch\)\);\s+VirtualProtect\(dst,\s+sizeof\(kPatch\),\s+oldProt,\s+\&tmp\);\s+return\s+ST_PATCHED;\s+\}\s+__except\s+\(EXCEPTION_EXECUTE_HANDLER\)\s+\{\s+return\s+ST_FAULT;\s+\}' @'
return DreamakerSehValue<int>([&]() -> int {
			uint8_t *prog = (uint8_t *)getProgram(hash);
			if (!prog) return ST_NOT_LOADED;
			uint8_t **pages = *(uint8_t ***)(prog + 0x10);
			uint32_t size   = *(uint32_t *)(prog + 0x1C);
			if (!pages || size < 0x1000 || size > 0x4000000) return ST_MISMATCH;

			uint8_t *dst = FindPatchSite(pages, size);
			if (!dst) return ST_MISMATCH;
			if (memcmp(dst, kPatch, sizeof(kPatch)) == 0) return ST_ALREADY;

			DWORD oldProt = 0, tmp = 0;
			if (!VirtualProtect(dst, sizeof(kPatch), PAGE_EXECUTE_READWRITE, &oldProt)) return ST_WRITE_FAIL;
			memcpy(dst, kPatch, sizeof(kPatch));
			VirtualProtect(dst, sizeof(kPatch), oldProt, &tmp);
			return ST_PATCHED;
		}, ST_FAULT);
'@
    Replace-SehBlock '__try\s+\{\s+program\s+=\s+reinterpret_cast<uintptr_t>\(getProgram\(script\)\);\s+\}\s+__except\s+\(EXCEPTION_EXECUTE_HANDLER\)\s+\{\s+return\s+false;\s+\}' @'
if (!DreamakerSehRun([&] {
			program = reinterpret_cast<uintptr_t>(getProgram(script));
		})) {
			return false;
		}
'@
    if ($script:sehSource -match '\b__(try|except|finally)\b') { throw 'Unrecognized SEH block in script.cpp. Update the build adapter before compiling.' }
    [IO.File]::WriteAllBytes($cpp,$encoding.GetBytes($script:sehSource))
    $sehC=Join-Path $tmp 'seh_guard.c'
    $sehText=@'
/* Compile this separately as C, without LTO or async C++ exceptions. */
int dreamaker_seh_invoke(void (*callback)(void *), void *context) {
    __try { callback(context); return 1; }
    __except (1) { return 0; }
}
'@
    [IO.File]::WriteAllText($sehC,$sehText,[Text.Encoding]::ASCII)
    $compat=Join-Path $tmp 'compat.h'
    $compatText=@'
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <windows.h>
static_assert(sizeof(void*) == 8, "Expected Windows x64");
static_assert(sizeof(DWORD) == 4, "Unexpected DWORD layout");
extern "C" int dreamaker_seh_invoke(void (*callback)(void *), void *context);
template <typename F> static bool DreamakerSehRun(F fn) {
    return dreamaker_seh_invoke([](void *context) { (*static_cast<F *>(context))(); }, &fn) != 0;
}
template <typename R, typename F> static R DreamakerSehValue(F fn, R failure) {
    R result = failure;
    if (!DreamakerSehRun([&] { result = fn(); })) return failure;
    return result;
}
'@
    [IO.File]::WriteAllText($compat,$compatText,[Text.Encoding]::ASCII)
}
$target='-target x86_64-windows-gnu'
$common=$target+' -std=gnu++14 -fno-lto -fms-extensions -Wno-writable-strings -Wno-constant-conversion -DWIN32 -DNDEBUG -D_CRT_SECURE_CPP_OVERLOAD_SECURE_NAMES=1'
$rc=1
$failure=$null
try {
    if ($animate) { Hide-DreamakerCursor; $pulseWatch.Restart(); Show-BuildPulse } else { Write-Host $label }
    Prepare-Source
    $sehObj=Join-Path $tmp 'seh_guard.obj'
    $sehCC='cc '+$target+' -O2 -fno-lto -fms-extensions -c '+(Quote-Path (Join-Path $tmp 'seh_guard.c'))+' -o '+(Quote-Path $sehObj)
    Invoke-Zig $sehCC 'seh-compile'
    if (-not (Test-Path -LiteralPath $sehObj -PathType Leaf)) { throw 'Zig compile did not create seh_guard.obj.' }
    $cc='c++ '+$common+' -O2 -Dmain=mod_main -include '+(Quote-Path (Join-Path $tmp 'compat.h'))+' -I '+(Quote-Path (Join-Path $src 'inc'))+' -c '+(Quote-Path (Join-Path $src 'script.cpp'))+' -o '+(Quote-Path $obj)
    try { Invoke-Zig $cc 'compile' } catch {
        $diagnostics=[IO.File]::ReadAllText((Join-Path $tmp 'compile.stderr.log'))
        if ($diagnostics -notmatch 'frontend command failed due to signal|unable to execute command: Segmentation fault|PLEASE ATTACH THE FOLLOWING FILES|LLVM ERROR:|Stack dump:') { throw }
        if (Test-Path -LiteralPath $obj) { Remove-Item -LiteralPath $obj -Force }
        Write-Host "`nCompiler crash detected. Retrying with reduced optimization (O1)..." -ForegroundColor Yellow
        Invoke-Zig ($cc.Replace(' -O2 ',' -O1 ')) 'compile-retry'
    }
    if (-not (Test-Path -LiteralPath $obj -PathType Leaf)) { throw 'Zig compile did not create script.obj.' }
    $ld='c++ '+$target+' -shared -O2 -fno-lto -s '+(Quote-Path $obj)+' '+(Quote-Path $sehObj)+' '+(Quote-Path $lib)+' -lpsapi -luser32 -lkernel32 -lntdll -o '+(Quote-Path $asi)
    Invoke-Zig $ld 'link'
    if (-not (Test-Path -LiteralPath $asi -PathType Leaf)) { throw 'Zig link did not create Dreamaker-Mod.asi.' }
    $rc=0
} catch { $failure=$_ } finally {
    try { if ($animate) { [Console]::WriteLine([string]$cr+$label+'  ') } } finally { Restore-DreamakerCursor }
    foreach ($log in $logs) {
        if ($rc -eq 0 -and (Test-Path -LiteralPath (Join-Path $tmp 'compile-retry.exit.log')) -and [IO.Path]::GetFileName($log) -in @('compile.stdout.log','compile.stderr.log')) { continue }
        if (Test-Path -LiteralPath $log -PathType Leaf) { Get-Content -LiteralPath $log -Encoding UTF8 | ForEach-Object { Write-Host $_ } }
    }
}
if ($failure) { Write-Host ('ERROR: '+$failure.Exception.Message) -ForegroundColor Red }
exit $rc
:__DREAMAKER_ZIG_BUILD_PS_END__

:__DREAMAKER_ZIG_SETUP_PS__
# __DREAMAKER_CURSOR_HELPER_BEGIN__
# Use the console screen buffer directly, even when stdout is redirected by the host.
$script:NativeCursorAvailable=$false
$script:FallbackCursorSaved=$false
$script:FallbackCursorVisible=$true
if (-not ('DreamakerBuildCursor' -as [type])) {
    try {
        Add-Type -ErrorAction Stop -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;
public static class DreamakerBuildCursor {
    [StructLayout(LayoutKind.Sequential)]
    private struct CursorInfo {
        public uint Size;
        [MarshalAs(UnmanagedType.Bool)] public bool Visible;
    }
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, ExactSpelling=true, SetLastError=true)]
    private static extern SafeFileHandle CreateFileW(string name, uint access, uint share,
        IntPtr security, uint disposition, uint flags, IntPtr template);
    [DllImport("kernel32.dll", SetLastError=true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool GetConsoleCursorInfo(SafeFileHandle output, out CursorInfo info);
    [DllImport("kernel32.dll", SetLastError=true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool SetConsoleCursorInfo(SafeFileHandle output, ref CursorInfo info);
    private static SafeFileHandle handle;
    private static CursorInfo original;
    public static bool Hide() {
        if (handle == null || handle.IsInvalid || handle.IsClosed) {
            SafeFileHandle h = CreateFileW("CONOUT$", 0xC0000000u, 3, IntPtr.Zero, 3, 0, IntPtr.Zero);
            if (h.IsInvalid) { h.Dispose(); return false; }
            CursorInfo info;
            if (!GetConsoleCursorInfo(h, out info)) { h.Dispose(); return false; }
            original = info;
            handle = h;
        }
        CursorInfo hidden = original;
        hidden.Visible = false;
        return SetConsoleCursorInfo(handle, ref hidden);
    }
    public static void Restore() {
        if (handle == null) return;
        try {
            if (!handle.IsInvalid && !handle.IsClosed)
                SetConsoleCursorInfo(handle, ref original);
        } finally { handle.Dispose(); handle = null; }
    }
}
'@
    } catch {
        # A restricted PowerShell host may disallow Add-Type; use the console fallback.
    }
}
$script:NativeCursorAvailable=($null -ne ('DreamakerBuildCursor' -as [type]))
function Hide-DreamakerCursor {
    if ($script:NativeCursorAvailable) {
        try { if ([DreamakerBuildCursor]::Hide()) { return } } catch {}
    }
    if (-not $script:FallbackCursorSaved) {
        $script:FallbackCursorVisible=$true
        try { $script:FallbackCursorVisible=[Console]::CursorVisible } catch {}
        $script:FallbackCursorSaved=$true
    }
    # A failed visibility query must not prevent attempting to hide the cursor.
    try { [Console]::CursorVisible=$false } catch {}
}
function Restore-DreamakerCursor {
    if ($script:FallbackCursorSaved) {
        try { [Console]::CursorVisible=$script:FallbackCursorVisible } catch {}
        $script:FallbackCursorSaved=$false
    }
    if ($script:NativeCursorAvailable) {
        try { [DreamakerBuildCursor]::Restore() } catch {}
    }
}
# __DREAMAKER_CURSOR_HELPER_END__

# Show real progress and pulse the ellipsis without moving the percentage field.
$script:ProgressLabel=''
$script:ProgressLast=-1
$script:ProgressLastPulse=-1
$script:ProgressWatch=[Diagnostics.Stopwatch]::new()
$script:ProgressInteractive=-not [Console]::IsOutputRedirected
function Show-Percent([long]$done,[long]$total) {
    $pct=0
    if ($total -gt 0) {
        $pct=[int][Math]::Min(99,[Math]::Max(0,[Math]::Floor(100.0*$done/$total)))
    }
    $pulse=1+([int][Math]::Floor($script:ProgressWatch.ElapsedMilliseconds/250.0) % 3)
    if ($script:ProgressInteractive -and ($pct -ne $script:ProgressLast -or $pulse -ne $script:ProgressLastPulse)) {
        $stem=$script:ProgressLabel.Substring(0,$script:ProgressLabel.Length-3)
        $dots=('.' * $pulse).PadRight(3)
        Hide-DreamakerCursor
        [Console]::Write("`r"+$stem+$dots+(' [ {0:000}% ]' -f $pct))
        Hide-DreamakerCursor
    }
    $script:ProgressLast=$pct
    $script:ProgressLastPulse=$pulse
}
function Start-Percent([string]$label) {
    $script:ProgressLabel=$label
    $script:ProgressLast=-1
    $script:ProgressLastPulse=-1
    $script:ProgressWatch.Restart()
    if ($script:ProgressInteractive) { Hide-DreamakerCursor }
    Show-Percent 0 1
}
function Stop-Percent([bool]$success) {
    $script:ProgressWatch.Stop()
    try {
        if ($success) {
            if ($script:ProgressInteractive) {
                [Console]::WriteLine("`r"+$script:ProgressLabel+' [ 100% ]')
            } else {
                Write-Host ($script:ProgressLabel+' [ 100% ]')
            }
        } elseif ($script:ProgressInteractive) {
            [Console]::WriteLine("`r"+$script:ProgressLabel+(' [ {0:000}% ]' -f [Math]::Max(0,$script:ProgressLast)))
        } else {
            Write-Host ($script:ProgressLabel+' failed.')
        }
    } finally {
        Restore-DreamakerCursor
    }
}
function Download-Zig([uri]$uri,[string]$part,[long]$expected) {
    $curl=Get-Command curl.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($curl) {
        $si=New-Object System.Diagnostics.ProcessStartInfo
        $si.FileName=$curl.Source
        $si.Arguments='--fail --location --silent --show-error --connect-timeout 20 --max-time 900 --retry 2 --retry-delay 2 --output "'+$part+'" "'+$uri.AbsoluteUri+'"'
        $si.UseShellExecute=$false
        $si.CreateNoWindow=$true
        $si.RedirectStandardError=$true
        $si.RedirectStandardOutput=$true
        $p=New-Object System.Diagnostics.Process
        $p.StartInfo=$si
        try {
            if (-not $p.Start()) { throw 'Could not start curl.' }
            $errTask=$p.StandardError.ReadToEndAsync()
            $outTask=$p.StandardOutput.ReadToEndAsync()
            while (-not $p.WaitForExit(100)) {
                $file=Get-Item -LiteralPath $part -ErrorAction SilentlyContinue
                if ($file) { Show-Percent $file.Length $expected } else { Show-Percent 0 $expected }
            }
            $p.WaitForExit()
            $err=$errTask.GetAwaiter().GetResult()
            $out=$outTask.GetAwaiter().GetResult()
            if ($p.ExitCode -ne 0) {
                throw ('Download failed. curl exit code: '+$p.ExitCode+'. '+$err+' '+$out)
            }
        } finally { $p.Dispose() }
    } else {
        # Streaming fallback for Windows installations without curl.exe.
        $request=[Net.HttpWebRequest]::Create($uri)
        $request.Timeout=900000
        $request.ReadWriteTimeout=900000
        $request.AllowAutoRedirect=$true
        $response=$request.GetResponse()
        try {
            $inputStream=$response.GetResponseStream()
            try {
                $outputStream=[IO.File]::Open($part,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::Read)
                try {
                    $buffer=New-Object byte[] 1048576
                    [long]$received=0
                    while ($true) {
                        $read=$inputStream.ReadAsync($buffer,0,$buffer.Length)
                        while (-not $read.Wait(100)) { Show-Percent $received $expected }
                        $count=$read.GetAwaiter().GetResult()
                        if ($count -le 0) { break }
                        $outputStream.Write($buffer,0,$count)
                        $received+=$count
                        Show-Percent $received $expected
                    }
                } finally { $outputStream.Dispose() }
            } finally { $inputStream.Dispose() }
        } finally { $response.Dispose() }
    }
    if ((Get-Item -LiteralPath $part).Length -ne $expected) { throw 'Downloaded ZIP has an unexpected size.' }
}
function Expand-Zig([string]$archive,[string]$stage) {
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zipReader=[IO.Compression.ZipFile]::OpenRead($archive)
    try {
        [long]$total=0
        foreach ($entry in $zipReader.Entries) { $total+=$entry.Length }
        [long]$done=0
        $basePath=[IO.Path]::GetFullPath($stage).TrimEnd([char]92,[char]47)+[IO.Path]::DirectorySeparatorChar
        $buffer=New-Object byte[] 1048576
        foreach ($entry in $zipReader.Entries) {
            $relative=$entry.FullName.Replace([char]47,[IO.Path]::DirectorySeparatorChar)
            if ([IO.Path]::IsPathRooted($relative) -or $relative.Contains(':')) { throw 'Invalid absolute path in Zig ZIP.' }
            $target=[IO.Path]::GetFullPath([IO.Path]::Combine($basePath,$relative))
            if (-not $target.StartsWith($basePath,[StringComparison]::OrdinalIgnoreCase)) { throw 'Invalid path outside the Zig extraction directory.' }
            if ([string]::IsNullOrEmpty($entry.Name)) {
                [IO.Directory]::CreateDirectory($target) | Out-Null
                continue
            }
            [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target)) | Out-Null
            $inputStream=$entry.Open()
            try {
                $outputStream=[IO.File]::Open($target,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
                try {
                    while (($count=$inputStream.Read($buffer,0,$buffer.Length)) -gt 0) {
                        $outputStream.Write($buffer,0,$count)
                        $done+=$count
                        Show-Percent $done $total
                    }
                } finally { $outputStream.Dispose() }
            } finally { $inputStream.Dispose() }
            [IO.File]::SetLastWriteTimeUtc($target,$entry.LastWriteTime.UtcDateTime)
        }
        if ($done -ne $total) { throw 'Extracted ZIP has an unexpected size.' }
    } finally { $zipReader.Dispose() }
}

try {
$ErrorActionPreference='Stop'; $ProgressPreference='SilentlyContinue'; [Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12; $index=Invoke-RestMethod -UseBasicParsing -TimeoutSec 45 -Headers @{'Cache-Control'='no-cache'} -Uri 'https://ziglang.org/download/index.json'; $stable=$index.PSObject.Properties | Where-Object { $_.Name -match '^\d+\.\d+\.\d+$' } | Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1; if (-not $stable) { throw 'No stable Zig release found in the official index.' }; $version=$stable.Name; $asset=$stable.Value.'x86_64-windows'; if (-not $asset -or ([string]$asset.shasum -notmatch '^[0-9a-fA-F]{64}$')) { throw 'The latest stable release has no valid Windows x64 archive.' }; $url=[uri]$asset.tarball; $name=[IO.Path]::GetFileName($url.AbsolutePath); if ($url.Scheme -ne 'https' -or $url.Host -ne 'ziglang.org' -or $name -notmatch '^[A-Za-z0-9._-]+\.zip$') { throw 'Invalid Zig download URL in the official index.' }; $root=$env:DREAMAKER_ROOT; $base=Join-Path $root 'zig'; $dirs=@(Get-ChildItem -LiteralPath $root -Directory -Force); $old=$dirs | Where-Object { $_.Name -ceq 'Zig' } | Select-Object -First 1; if ($old -and -not ($dirs | Where-Object { $_.Name -ceq 'zig' })) { $rename=Join-Path $root ('zig.rename-'+[Guid]::NewGuid().ToString('N')); [IO.Directory]::Move($old.FullName,$rename); try { [IO.Directory]::Move($rename,$base) } catch { [IO.Directory]::Move($rename,$old.FullName); throw } }; $side=Join-Path $base $version; $result=Join-Path $env:BUILD_TMP 'zig-path.txt'; function Has-Zig([string]$dir) { $exe=Join-Path $dir 'zig.exe'; if (-not (Test-Path -LiteralPath $exe -PathType Leaf) -or -not (Test-Path -LiteralPath (Join-Path $dir 'lib') -PathType Container)) { return $false }; try { $v=& $exe version 2>$null; return ($LASTEXITCODE -eq 0 -and ([string]$v).Trim() -eq $version) } catch { return $false } }; if (Has-Zig $base) { Set-Content -LiteralPath $result -Value 'zig\zig.exe' -Encoding ASCII; exit 0 }; if (Has-Zig $side) { Set-Content -LiteralPath $result -Value ('zig\'+$version+'\zig.exe') -Encoding ASCII; exit 0 }; $dest=$base; $rel='zig\zig.exe'; if (Test-Path -LiteralPath $base) { $dest=$side; $rel='zig\'+$version+'\zig.exe' }; if (Test-Path -LiteralPath $dest) { throw 'The destination Zig directory already exists but is incomplete or has the wrong version. Rename it and retry.' }; $zip=Join-Path $root $name; $hash=[string]$asset.shasum; if (-not (Test-Path -LiteralPath $zip -PathType Leaf)) { $part=$zip+'.part-'+[Guid]::NewGuid().ToString('N'); [long]$expected=$asset.size; if ($expected -le 0) { throw 'Invalid ZIP size in the official Zig index.' }; Start-Percent ('Preparing Zig '+$version+'...'); $downloadOK=$false; try { Download-Zig $url $part $expected; if ((Get-FileHash -LiteralPath $part -Algorithm SHA256).Hash -ne $hash) { throw 'Downloaded ZIP has an invalid SHA-256.' }; Move-Item -LiteralPath $part -Destination $zip; $downloadOK=$true } finally { Stop-Percent $downloadOK } }; if ((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash -ne $hash) { throw 'Existing ZIP has an invalid SHA-256. Rename it and retry.' }; Start-Percent 'Extracting Zig...'; $extractOK=$false; try { $stage=Join-Path $root ('zig.extracting-'+[Guid]::NewGuid().ToString('N')); New-Item -ItemType Directory -Path $stage | Out-Null; Expand-Zig $zip $stage; $extractOK=$true } finally { Stop-Percent $extractOK }; $src=$stage; if (-not (Has-Zig $src)) { $dirs=@(Get-ChildItem -LiteralPath $stage -Directory -Force | Where-Object { Has-Zig $_.FullName }); if ($dirs.Count -ne 1) { throw 'Invalid Zig ZIP layout or compiler version.' }; $src=$dirs[0].FullName }; [IO.Directory]::Move($src,$dest); if ($src -ne $stage -and -not (Get-ChildItem -LiteralPath $stage -Force)) { [IO.Directory]::Delete($stage) }; Set-Content -LiteralPath $result -Value $rel -Encoding ASCII; Write-Host 'Zig installed.'
} finally { Restore-DreamakerCursor }
