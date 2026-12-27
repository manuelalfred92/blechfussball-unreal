# G0 Gate - Grafik-Ausgangsmessung

- Datum/Uhrzeit: 2026-12-25 14:00:06
- Ergebnis: PASS
- Hinweis: Ein FPS-Wert, der gemessen wurde, waehrend STRATA aktiv ist, ist nur indikativ (STRATA belegt den Grafikspeicher). Fuer einen gueltigen Wert STRATA vorher beenden.

## Befehle

``powershell
& "C:\Users\manue\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" BlechfussballEditor Win64 Development "-Project=C:\Users\manue\Documents\Craft Anything\Blechfussball Unreal\app\Blechfussball.uproject" -WaitMutex
& "C:\Users\manue\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" "C:\Users\manue\Documents\Craft Anything\Blechfussball Unreal\app\Blechfussball.uproject" -game -autoshot -physics=rocketsim -unattended -nopause "-abslog=C:\Users\manue\Documents\Craft Anything\Blechfussball Unreal\app\.ai\grafik\autoshot.log"
& "C:\Users\manue\Documents\Craft Anything\Blechfussball Unreal\app\tools\art\assetgate.ps1"
``

## FPS

- Editor-ExitCode: 0
- BF FPSAVG-Zeilen im Log: 1
- `BF FPSAVG 147.75`

## Screenshots

- C:\Users\manue\Documents\Craft Anything\Blechfussball Unreal\app\.ai\grafik\G0_before_2026-12-25_3.png (4098016 Bytes, Quelle: C:/Users/manue/Documents/Craft Anything/Blechfussball Unreal/app/Saved/Screenshots/BF_autoshot_kickoff.png)
- C:\Users\manue\Documents\Craft Anything\Blechfussball Unreal\app\.ai\grafik\G0_before_2026-12-25_4.png (3337258 Bytes, Quelle: C:/Users/manue/Documents/Craft Anything/Blechfussball Unreal/app/Saved/Screenshots/BF_autoshot_drive.png)

- Quellordner: C:\Users\manue\Documents\Craft Anything\Blechfussball Unreal\app\Saved\Screenshots
- Lauf-Log: C:\Users\manue\Documents\Craft Anything\Blechfussball Unreal\app\.ai\grafik\autoshot.log

## Source/License-Gate (tools\art\assetgate.ps1)

- ExitCode: 0

``text
LIC: RocketSim -> LICENSE (+ Bullet-LICENSE.txt, LICENSE)
UE-generated Content files: 1 (uasset/umap, project-generated)
CC0 catalog: .ai/plan/ASSETS.md present
ASSETGATE OK

``
