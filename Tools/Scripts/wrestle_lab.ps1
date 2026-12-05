# Run the wrestling lab offscreen: lab.ps1 <tag> <seconds> <pair> <shot interval>
# -Off "LookAt,Grip" switches those sib.Wrestle.* touches off, for a before/after comparison.
# -Extra "-WrestleMe" adds switches to the game's command line (the lab wrestles her itself).
# -Res "1920x1080" for the trailer (with -Extra "-benchmark -fps=30" and -Every 0.03 for every frame).
param([string]$Tag = "run", [int]$Seconds = 80, [int]$Pair = 0, [string]$Every = "0.25", [string]$Off = "", [string]$Extra = "", [string]$Res = "1280x720")
$proj = "C:\Users\wpark\projects\sibelius-game"
$shots = "$proj\Saved\Screenshots\WindowsEditor"
$out = "$proj\Saved\WrestleLab\$Tag"
Remove-Item "$shots\Wrestle_*.png" -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force -Path $out | Out-Null
Remove-Item "$out\*" -ErrorAction SilentlyContinue
$a = "`"$proj\SibeliusGame.uproject`" /Game/Developers/wpark/WrestleLab/L_WrestleLab -game -RenderOffscreen -ResX=$($Res.Split('x')[0]) -ResY=$($Res.Split('x')[1]) -windowed -WrestleShots=$Every -WrestleLog -WrestlePair=$Pair -unattended -nosplash -nosound -nop4 -log -abslog=`"$out\lab.log`""
if ($Extra) { $a += " $Extra" }
if ($Off) { $a +=" -ExecCmds=`"" + ((($Off -split ',') | ForEach-Object { "sib.Wrestle.$($_.Trim()) 0" }) -join ', ') + "`"" }
$p = Start-Process -FilePath "C:\Program Files\Epic Games\UE_5.7\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $a -PassThru
Start-Sleep -Seconds $Seconds
Stop-Process -Id $p.Id -Force
Start-Sleep -Seconds 1
Move-Item "$shots\Wrestle_*.png" $out -ErrorAction SilentlyContinue
"shots: " + (Get-ChildItem "$out\Wrestle_*.png").Count
