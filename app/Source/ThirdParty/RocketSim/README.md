# RocketSim (Third Party)

- Projekt: https://github.com/ZealanL/RocketSim.git
- Commit: `c2baacb8f4b441dd8505e63c2aeb5a1679b60b02`
- Lizenz: MIT (siehe `LICENSE`, Copyright (c) 2022 ZealanL); Bullet (zlib)
  unter `Bullet-LICENSE.txt` (aus `libsrc/bullet3-3.24/LICENSE.txt` des Klons,
  wird von `tools\build_rocketsim.ps1` mitkopiert).
- Enthalten: nur Header (`src/`, `libsrc/bullet3-3.24/`), `LICENSE`,
  `Bullet-LICENSE.txt` und die vorkompilierten Bibliotheken
  `lib/Win64/Release/RocketSim.lib` sowie `lib/Linux/Release/libRocketSim.a`.
  Keine RocketSim-`.cpp`-Dateien, kein Spielcode aus Rocket League.
- Erneutes Bauen Win64: `tools\build_rocketsim.ps1 -RocketSimDir <Checkout>`
  (CMake, Visual Studio 17 2022, x64, Release, C++20, `/MD`).
- Erneutes Bauen Linux (28.12.2026, x64): statische `libRocketSim.a` aus demselben
  Checkout (Commit c2baacb8 + Patches, gleiche Header) mit der UE-Cross-Toolchain
  `v26_clang-20.1.8-rockylinux8` (clang 20.1.8, rockylinux8-Sysroot, `-stdlib=libc++`,
  `-fPIC`, Release, C++20) per CMake + Ninja
  (`-DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=x86_64`,
  `CMAKE_C_COMPILER_TARGET/CMAKE_CXX_COMPILER_TARGET=x86_64-unknown-linux-gnu`,
  `CMAKE_SYSROOT=<Toolchain>\x86_64-unknown-linux-gnu`, `CMAKE_AR=llvm-ar.exe`,
  `CMAKE_CXX_FLAGS="-stdlib=libc++ -fPIC"`).
- Verbrauch: Unreal-Modul `Source/BFRocketSim` (`BFRocketSim.Build.cs`
  verlinkt die Lib, `Private/BFRocketSim.cpp` bindet die Header ein).
- **Lokale Anpassung P11-6 (26.12.2026):** In `src/RLConst.h` sind
  `ARENA_EXTENT_X` und `ARENA_EXTENT_Y` von 4096/5120 auf `* 1.15` gesetzt
  (4710,4 / 5888 uu). Grund: RocketSim legt fuer Soccar feste Seitenwand-Ebenen
  bei `|RS.x| = ARENA_EXTENT_X` an; bei der 15-%-Arena lagen die sonst als
  unsichtbare Wand bei 4096 uu im Feld. `RocketSim.lib` aus dem Spike-Checkout
  (Commit c2baacb8 + diese Änderungen) neu gebaut. Zusätzlich P11-7 (26.12.2026):
  `ARENA_HEIGHT = 2048.f * 1.15` (2355,2 uu, Arenadach 15 % höher).
  Bei einem erneuten Build mit `tools\build_rocketsim.ps1` muss die Änderung in
  `RLConst.h` des Checkouts vorhanden sein.
