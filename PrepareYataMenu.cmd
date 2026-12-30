@echo off
setlocal
cd /d "%~dp0"
powershell.exe -NoProfile -Command "$ErrorActionPreference='Stop'; $p=Join-Path (Get-Location) 'Source\Aisle_Rush\Aisle_Rush.Build.cs'; $s=[IO.File]::ReadAllText($p); $active=$s -replace '(?m)//.*$', ''; $q=[string][char]34; $deps=@('Slate','SlateCore') | Where-Object { !$active.Contains($q+$_+$q) }; if ($deps) { $rx=[regex]'(?m)^([ \t]*)PCHUsage\s*=\s*[^;]+;'; if ($rx.Matches($s).Count -ne 1) {throw 'Add Slate and SlateCore dependencies to Build.cs manually.'}; $line='PrivateDependencyModuleNames.AddRange(new string[] { '+(($deps | ForEach-Object {$q+$_+$q}) -join ', ')+' });'; $new=$rx.Replace($s,('$0'+[Environment]::NewLine+'$1'+$line),1); [IO.Directory]::CreateDirectory('Saved\YataBackup') | Out-Null; [IO.File]::Copy($p,('Saved\YataBackup\Build-'+[DateTime]::Now.Ticks+'.txt')); [IO.File]::WriteAllText($p,$new,[Text.UTF8Encoding]::new($false)); Write-Host 'Added missing dependencies.' }; Write-Host 'Menu ready to build. Build Aisle_RushEditor Win64 Development.'"
if errorlevel 1 echo Check project path and errors above.
pause
