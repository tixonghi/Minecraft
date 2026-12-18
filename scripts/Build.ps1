param([switch]$Configured,[switch]$Incremental)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
Set-Location -LiteralPath $root
if(-not $Configured -and -not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    $candidates=@(
        'C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat',
        'C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat',
        'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
    )
    $setup=$candidates | Where-Object {Test-Path -LiteralPath $_} | Select-Object -First 1
    if(-not $setup) {throw 'Install Visual Studio C++ Build Tools and the Windows 10/11 SDK.'}
    $command='call "'+$setup+'" >nul && powershell.exe -NoProfile -ExecutionPolicy Bypass -File "'+$PSCommandPath+'" -Configured'
    if($Incremental) {$command+=' -Incremental'}
    & $env:ComSpec /d /s /c $command
    exit $LASTEXITCODE
}
New-Item -ItemType Directory -Force -Path build,build/package,dist,tools,third_party | Out-Null
$commit='6d910d5487d11ca567b61c7824b0c78c569d62f0'
if(-not (Test-Path 'third_party\imgui\imgui.cpp')) {
    $archive=Join-Path $root 'tools\imgui.zip'
    Invoke-WebRequest -UseBasicParsing -Uri "https://github.com/ocornut/imgui/archive/$commit.zip" -OutFile $archive
    $expected=(Get-Content dependencies.lock.json -Raw | ConvertFrom-Json).imgui.archive_sha256
    if((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant() -ne $expected) {throw 'Dear ImGui archive checksum mismatch.'}
    Expand-Archive -LiteralPath $archive -DestinationPath third_party -Force
    Move-Item -LiteralPath "third_party\imgui-$commit" -Destination 'third_party\imgui'
}
$minhookCommit='c3fcafdc10146beb5919319d0683e44e3c30d537'
if(-not (Test-Path 'third_party\minhook\src\hook.c')) {
    $archive=Join-Path $root 'tools\minhook.zip'
    Invoke-WebRequest -UseBasicParsing -Uri "https://github.com/TsudaKageyu/minhook/archive/$minhookCommit.zip" -OutFile $archive
    $expected=(Get-Content dependencies.lock.json -Raw | ConvertFrom-Json).minhook.archive_sha256
    if((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant() -ne $expected) {throw 'MinHook archive checksum mismatch.'}
    Expand-Archive -LiteralPath $archive -DestinationPath third_party -Force
    Move-Item -LiteralPath "third_party\minhook-$minhookCommit" -Destination 'third_party\minhook'
}
$jdkCandidates=@()
if($env:JAVA_HOME) {$jdkCandidates+= $env:JAVA_HOME}
$jdkCandidates+=@(Get-ChildItem -LiteralPath 'C:\Program Files\Eclipse Adoptium' -Directory -ErrorAction SilentlyContinue | ForEach-Object {$_.FullName})
$jdkCandidates+=@(Get-ChildItem -LiteralPath 'C:\Program Files\Java' -Directory -ErrorAction SilentlyContinue | ForEach-Object {$_.FullName})
$jdkPath=$jdkCandidates | Where-Object { (Test-Path (Join-Path $_ 'include\jni.h')) -and (Test-Path (Join-Path $_ 'bin\javac.exe')) } | Select-Object -First 1
if(-not $jdkPath) {throw 'Java 25 JDK not found. Install JDK 25 or set JAVA_HOME.'}
$jdk=[pscustomobject]@{FullName=$jdkPath}
$game=if($env:MINECRAFT_GAME) {$env:MINECRAFT_GAME} else {'C:\Minecraft\game'}
$gameJar=Join-Path $game 'versions/Fabric 26.2/Fabric 26.2.jar'
if(-not (Test-Path -LiteralPath $gameJar)) {throw "Fabric 26.2 jar not found: $gameJar"}
if(-not (Test-Path -LiteralPath (Join-Path $game 'libraries'))) {throw "Minecraft libraries folder not found: $(Join-Path $game 'libraries')"}
$bridgeSource=(Get-ChildItem -LiteralPath src/game/bridge -Filter *.java | Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1).FullName
$bridgeClass=Join-Path $root 'build/bridge/cc/leonware/internal/Bridge.class'
if(-not (Test-Path -LiteralPath $bridgeClass) -or (Get-Item -LiteralPath $bridgeSource).LastWriteTimeUtc -gt (Get-Item -LiteralPath $bridgeClass).LastWriteTimeUtc) {
    if(Test-Path -LiteralPath 'build/bridge/cc/leonware/internal') {
        Get-ChildItem -LiteralPath 'build/bridge/cc/leonware/internal' -Filter '*.class' | ForEach-Object {
            Remove-Item -LiteralPath $_.FullName -Force
        }
    }
    # Use the game directory resolved above (C:\Minecraft\game by default).
    $classpath=@((Join-Path $game 'versions/Fabric 26.2/Fabric 26.2.jar'))
    $classpath+=@(Get-ChildItem -LiteralPath (Join-Path $game 'libraries') -Filter *.jar -Recurse | ForEach-Object {$_.FullName})
    $arguments=@('-encoding','UTF-8','-classpath',($classpath -join ';'),'-d','build/bridge')
    $arguments+=@(Get-ChildItem -LiteralPath src/game/bridge -Filter *.java | ForEach-Object {$_.FullName})
    $quoted=$arguments | ForEach-Object {'"'+$_.Replace('\','/')+'"'}
    [System.IO.File]::WriteAllLines((Join-Path $root 'build/bridge-javac.args'),$quoted,[System.Text.UTF8Encoding]::new($false))
    & (Join-Path $jdk.FullName 'bin/javac.exe') '@build/bridge-javac.args'
    if($LASTEXITCODE -ne 0) {throw 'Embedded JVM bridge compilation failed.'}
}
& python scripts/build_jvm_bundle.py
if($LASTEXITCODE -ne 0) {throw 'JVM bundle packaging failed.'}
if(-not (Test-Path -LiteralPath 'build/freetype/freetype.lib')) {
    if(-not (Test-Path -LiteralPath 'third_party/freetype-VER-2-14-1/CMakeLists.txt')) {
        $archive=Join-Path $root 'tools/freetype.zip'
        Invoke-WebRequest -UseBasicParsing -Uri 'https://github.com/freetype/freetype/archive/refs/tags/VER-2-14-1.zip' -OutFile $archive
        $expected=(Get-Content dependencies.lock.json -Raw | ConvertFrom-Json).freetype.archive_sha256
        if((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant() -ne $expected) {throw 'FreeType archive checksum mismatch.'}
        Expand-Archive -LiteralPath $archive -DestinationPath third_party -Force
    }
    $cmake=Join-Path $root 'tools/buildtools/cmake/data/bin/cmake.exe'
    if(-not (Test-Path -LiteralPath $cmake)) {
        & python -m pip install --disable-pip-version-check --target tools/buildtools 'cmake==4.4.4'
        if($LASTEXITCODE -ne 0) {throw 'CMake installation failed.'}
    }
    & $cmake -S third_party/freetype-VER-2-14-1 -B build/freetype -G 'NMake Makefiles' -DCMAKE_BUILD_TYPE=Release '-DCMAKE_C_FLAGS_RELEASE=/O2 /DNDEBUG /MT' -DCMAKE_POLICY_DEFAULT_CMP0091=NEW -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded -DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_PNG=ON -DFT_DISABLE_ZLIB=ON -DFT_DISABLE_BZIP2=ON -DFT_DISABLE_BROTLI=ON
    if($LASTEXITCODE -ne 0) {throw 'FreeType configuration failed.'}
    & $cmake --build build/freetype --config Release
    if($LASTEXITCODE -ne 0) {throw 'FreeType compilation failed.'}
}
$flags=@('/nologo','/c','/std:c++20','/EHsc','/O2','/MT','/W4','/utf-8','/Zi','/DUNICODE','/D_UNICODE','/D_WIN32_WINNT=0x0A00','/Isrc','/Ithird_party/imgui','/Ithird_party/minhook/include','/Fobuild/','/Fdbuild/compiler.pdb')
$flags += @(('/I'+(Join-Path $jdk.FullName 'include')),('/I'+(Join-Path $jdk.FullName 'include\win32')))
$flags += @('/Ibuild/freetype/include','/Ithird_party/freetype-VER-2-14-1/include')
$flags += @(Get-ChildItem src -Directory -Recurse | ForEach-Object {'/I'+$_.FullName})
$sources=@(Get-ChildItem src -Filter '*.cpp' -Recurse | ForEach-Object {$_.FullName})
$sources += @(
    'third_party/imgui/imgui.cpp','third_party/imgui/imgui_draw.cpp','third_party/imgui/imgui_tables.cpp','third_party/imgui/imgui_widgets.cpp',
    'third_party/imgui/backends/imgui_impl_win32.cpp','third_party/imgui/backends/imgui_impl_dx11.cpp','third_party/imgui/backends/imgui_impl_opengl3.cpp',
    'third_party/imgui/misc/freetype/imgui_freetype.cpp',
    'third_party/minhook/src/buffer.c','third_party/minhook/src/hook.c','third_party/minhook/src/trampoline.c','third_party/minhook/src/hde/hde64.c','tests/host.cpp','tests/settings_test.cpp','tests/aim_motion_test.cpp','tests/trigger_logic_test.cpp','tests/module_ui_test.cpp','tests/app_reset_test.cpp')
$compile=$sources
if($Incremental) {
    $headerTime=(Get-ChildItem src -Filter *.hpp -Recurse | Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1).LastWriteTimeUtc
    $compile=@($sources | Where-Object {
        $object=Join-Path $root ('build/'+[System.IO.Path]::GetFileNameWithoutExtension($_)+'.obj')
        -not (Test-Path -LiteralPath $object) -or
        (Get-Item -LiteralPath $_).LastWriteTimeUtc -gt (Get-Item -LiteralPath $object).LastWriteTimeUtc -or
        (($_.Contains('\src\') -or $_.StartsWith('tests/')) -and $headerTime -gt (Get-Item -LiteralPath $object).LastWriteTimeUtc)
    })
}
if($compile.Count) {
    & cl.exe @flags @compile
    if($LASTEXITCODE -ne 0) {throw 'C++ compilation failed.'}
}
& rc.exe /nologo /I. /fobuild/Leon.res src/resources/Leon.rc
if($LASTEXITCODE -ne 0) {throw 'Resource compilation failed.'}
$base=@('build/common.obj','build/resources.obj','build/renderer.obj','build/menu.obj','build/hud.obj','build/menu_layout.obj','build/module_settings.obj','build/widgets.obj','build/settings.obj','build/imgui_freetype.obj','build/imgui.obj','build/imgui_draw.obj','build/imgui_tables.obj',
    'build/imgui_widgets.obj','build/imgui_impl_win32.obj','build/imgui_impl_dx11.obj')
$libs=@('build/freetype/freetype.lib','d3d11.lib','dxgi.lib','dcomp.lib','opengl32.lib','d3dcompiler.lib','dwmapi.lib','imm32.lib','user32.lib','gdi32.lib','ole32.lib','windowscodecs.lib','shell32.lib','advapi32.lib','uuid.lib','bcrypt.lib','windowsapp.lib')
$link=@('/link','/SUBSYSTEM:WINDOWS','/DYNAMICBASE','/NXCOMPAT','/OPT:REF','/OPT:ICF','/DEBUG:FULL')
& rc.exe /nologo /I. /fobuild/Font.res src/resources/font.rc
if($LASTEXITCODE -ne 0) {throw 'Font resource compilation failed.'}
& cl.exe /nologo /LD /Febuild/Leon.Internal.dll build/runtime.obj build/telemetry.obj build/internal_renderer.obj build/gpu_blur.obj build/capture_filter.obj build/capture_surface.obj build/player_esp.obj build/name_tags.obj build/game_bridge.obj build/native_features.obj build/scene_features.obj build/no_delay.obj build/client_access.obj build/aim_assist.obj build/aim_motion.obj build/trigger_bot.obj build/trigger_logic.obj build/imgui_impl_opengl3.obj build/buffer.obj build/hook.obj build/trampoline.obj build/hde64.obj @base build/Font.res @libs @link /PDB:build/Leon.Internal.pdb /IMPLIB:build/Leon.Internal.lib
if($LASTEXITCODE -ne 0) {throw 'DLL linking failed.'}
$notices=(Get-Content third_party/imgui/LICENSE.txt -Raw -Encoding UTF8)+"`r`n`r`n"+(Get-Content assets/LICENSE.Nunito.txt -Raw -Encoding UTF8)+"`r`n`r`n"+(Get-Content third_party/minhook/LICENSE.txt -Raw -Encoding UTF8)+"`r`n`r`n"+(Get-Content assets/fonts/LICENSE.SF-Pro.txt -Raw -Encoding UTF8)+"`r`n`r`n"+(Get-Content third_party/freetype-VER-2-14-1/docs/FTL.TXT -Raw -Encoding UTF8)+"`r`n`r`n"+(Get-Content assets/LICENSE.Cupertino.txt -Raw -Encoding UTF8)
[System.IO.File]::WriteAllText((Join-Path $root 'build/THIRD-PARTY-NOTICES.txt'),$notices,[System.Text.UTF8Encoding]::new($false))
& rc.exe /nologo /I. /fobuild/Payload.res src/resources/payload.rc
if($LASTEXITCODE -ne 0) {throw 'Payload resource compilation failed.'}
& cl.exe /nologo /Febuild/package/LeonWare.exe build/launcher.obj build/injector.obj build/app_reset.obj build/loader_ui.obj @base build/Font.res build/Payload.res build/Leon.res @libs @link /MANIFEST:NO /PDB:build/Leon.pdb
if($LASTEXITCODE -ne 0) {throw 'Launcher linking failed.'}
& cl.exe /nologo /Febuild/Leon.TestTools.exe build/launcher.obj build/injector.obj build/app_reset.obj build/loader_ui.obj @base build/Font.res build/Payload.res @libs @link /MANIFEST:EMBED /PDB:build/Leon.TestTools.pdb
if($LASTEXITCODE -ne 0) {throw 'Test tool linking failed.'}
& cl.exe /nologo /Febuild/Leon.TestHost.exe build/host.obj user32.lib gdi32.lib opengl32.lib @link /MANIFEST:EMBED /PDB:build/Leon.TestHost.pdb
if($LASTEXITCODE -ne 0) {throw 'Test host linking failed.'}
& cl.exe /nologo /Febuild/Leon.SettingsTest.exe build/settings_test.obj build/settings.obj build/common.obj user32.lib advapi32.lib /link /SUBSYSTEM:CONSOLE /DYNAMICBASE /NXCOMPAT /OPT:REF
if($LASTEXITCODE -ne 0) {throw 'Settings test linking failed.'}
& build/Leon.SettingsTest.exe
if($LASTEXITCODE -ne 0) {throw 'Settings checks failed.'}
& cl.exe /nologo /Febuild/Leon.AimMotionTest.exe build/aim_motion_test.obj build/aim_motion.obj /link /SUBSYSTEM:CONSOLE /DYNAMICBASE /NXCOMPAT /OPT:REF
if($LASTEXITCODE -ne 0) {throw 'Aim motion test linking failed.'}
& build/Leon.AimMotionTest.exe
if($LASTEXITCODE -ne 0) {throw 'Aim motion checks failed.'}
& cl.exe /nologo /Febuild/Leon.TriggerLogicTest.exe build/trigger_logic_test.obj build/trigger_logic.obj /link /SUBSYSTEM:CONSOLE /DYNAMICBASE /NXCOMPAT /OPT:REF
if($LASTEXITCODE -ne 0) {throw 'Trigger test linking failed.'}
& build/Leon.TriggerLogicTest.exe
if($LASTEXITCODE -ne 0) {throw 'Trigger checks failed.'}
& cl.exe /nologo /Febuild/Leon.ModuleUiTest.exe build/module_ui_test.obj @base @libs /link /SUBSYSTEM:CONSOLE /DYNAMICBASE /NXCOMPAT /OPT:REF
if($LASTEXITCODE -ne 0) {throw 'Module UI test linking failed.'}
& build/Leon.ModuleUiTest.exe
if($LASTEXITCODE -ne 0) {throw 'Module UI checks failed.'}
& cl.exe /nologo /Febuild/Leon.AppResetTest.exe build/app_reset_test.obj build/app_reset.obj build/injector.obj @base @libs /link /SUBSYSTEM:CONSOLE /DYNAMICBASE /NXCOMPAT /OPT:REF
if($LASTEXITCODE -ne 0) {throw 'App reset test linking failed.'}
& build/Leon.AppResetTest.exe
if($LASTEXITCODE -ne 0) {throw 'App reset checks failed.'}
try {
    Copy-Item -LiteralPath build/package/LeonWare.exe -Destination dist/LeonWare.exe -Force
} catch {
    Write-Warning 'Close the old launcher to replace dist/LeonWare.exe. The new EXE is in build/package/LeonWare.exe.'
}
Get-FileHash build/package/LeonWare.exe -Algorithm SHA256 | Format-Table -AutoSize
