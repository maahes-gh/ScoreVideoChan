param([string]$QtDir = "$PSScriptRoot/out/Qt/6.8.3/msvc2022_64", [switch]$Package, [switch]$Installer)
$ErrorActionPreference = 'Stop'
$previousPath = $env:Path
$QtDir = (Resolve-Path -LiteralPath $QtDir).Path
Push-Location -LiteralPath $PSScriptRoot
try {
    $vswhere = "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe"
    if (Test-Path $vswhere) {
        $vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if ($vs) { $env:Path = "$vs/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin;$env:Path" }
    }
    $env:Path = "$QtDir/bin;$env:Path"
    cmake -S . -B out/build -G 'Visual Studio 17 2022' -A x64 "-DCMAKE_PREFIX_PATH=$QtDir"
    if ($LASTEXITCODE) { throw 'CMakeの設定に失敗しました。' }
    cmake --build out/build --config Release --parallel 4
    if ($LASTEXITCODE) { throw 'ビルドに失敗しました。' }
    ctest --test-dir out/build -C Release --parallel 4 --output-on-failure
    if ($LASTEXITCODE) { throw 'テストに失敗しました。' }
    if ($Package -or $Installer) {
        # 前に置いたDLLが残って混ざらないようにする。
        if (Test-Path out/app) { Get-ChildItem out/app -Recurse -Filter *.dll | Remove-Item }
        cmake --install out/build --config Release --prefix out/app
        if ($LASTEXITCODE) { throw 'コピーに失敗しました。' }
        # 使わない部品は置かない。音はWindowsの再生機能で鳴らすので、Qt付属のFFmpegも要らない。
        & "$QtDir/bin/windeployqt.exe" --release --no-translations --no-compiler-runtime --no-ffmpeg `
            --no-system-d3d-compiler --no-system-dxc-compiler --no-opengl-sw `
            --skip-plugin-types 'generic,networkinformation,styles,iconengines' `
            --exclude-plugins 'ffmpegmediaplugin,qcertonlybackend,qgif,qsvg' out/app/ScoreVideoChan.exe
        if ($LASTEXITCODE) { throw 'Qtの配置に失敗しました。' }
        # Visual C++ランタイムのうち、実際に読み込まれるDLLを並べて置き、開発環境のないPCでも起動できるようにする。
        $runtime = Get-ChildItem "$vs/VC/Redist/MSVC/*/x64/Microsoft.VC*.CRT" -Directory | Sort-Object FullName | Select-Object -Last 1
        if (!$runtime) { throw 'Visual C++ランタイムが見つかりません。' }
        $dumpbin = Get-ChildItem "$vs/VC/Tools/MSVC/*/bin/Hostx64/x64/dumpbin.exe" | Select-Object -Last 1
        if (!$dumpbin) { throw 'dumpbinが見つかりません。' }
        do { # 置いたDLLが別のDLLを使うこともあるので、増えなくなるまで調べる
            $needed = Get-ChildItem out/app -Recurse -Include *.exe, *.dll | ForEach-Object { & $dumpbin /nologo /dependents $_ } |
                ForEach-Object Trim | Sort-Object -Unique
            $new = Get-ChildItem "$runtime/*.dll" | Where-Object { $_.Name -in $needed -and !(Test-Path "out/app/$($_.Name)") }
            $new | Copy-Item -Destination out/app
        } while ($new)
    }
    if ($Installer) {
        $inno = @("$PSScriptRoot/out/inno/ISCC.exe", "${env:ProgramFiles(x86)}/Inno Setup 6/ISCC.exe",
            "$env:LOCALAPPDATA/Programs/Inno Setup 6/ISCC.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
        if (!$inno) { throw 'Inno Setup 6が見つかりません。https://jrsoftware.org/isdl.php から入手してください。' }
        $version = [regex]::Match((Get-Content CMakeLists.txt -Raw), 'project\(\S+ VERSION ([\d.]+)').Groups[1].Value
        & $inno /Qp "/DVersion=$version" installer/ScoreVideoChan.iss
        if ($LASTEXITCODE) { throw 'インストーラーを作成できませんでした。' }
    }
} finally {
    $env:Path = $previousPath
    Pop-Location
}
