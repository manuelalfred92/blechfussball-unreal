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
- Erneutes Bauen Linux (28.12.2026, x64; P13: Originalmass): statische `libRocketSim.a` aus demselben
  Checkout (Commit c2baacb8 + Patches P12e/P12l, gleiche Header) mit der UE-Cross-Toolchain
  `v26_clang-20.1.8-rockylinux8` (clang 20.1.8, rockylinux8-Sysroot, `-stdlib=libc++`,
  `-fPIC`, Release, C++20) per CMake + Ninja
  (`-DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=x86_64`,
  `CMAKE_C_COMPILER_TARGET/CMAKE_CXX_COMPILER_TARGET=x86_64-unknown-linux-gnu`,
  `CMAKE_SYSROOT=<Toolchain>\x86_64-unknown-linux-gnu`, `CMAKE_AR=llvm-ar.exe`,
  `CMAKE_CXX_FLAGS="-stdlib=libc++ -fPIC"`).
- Verbrauch: Unreal-Modul `Source/BFRocketSim` (`BFRocketSim.Build.cs`
  verlinkt die Lib, `Private/BFRocketSim.cpp` bindet die Header ein).
- **Arena im Originalmass (P13, 28.12.2026):** `src/RLConst.h` ist unveraendert
  (ARENA_EXTENT_X 4096, ARENA_EXTENT_Y 5120, ARENA_HEIGHT 2048). Die fruehere
  lokale Anpassung P11-6/P11-7 (1,15x: 4710,4/5888/2355,2) ist zurueckgenommen,
  der Patch `patches/P11-6_RLConst_arenascale.patch` geloescht;
  `tools\build_rocketsim.ps1` bricht ab, wenn die 1,15x-Werte wieder im Checkout
  stehen. Patches im Checkout: P12e (`CarConfig`, Compound-Hitbox) und
  P12l (`BoostPad.cpp`, kein Pickup bei vollem Boost).
