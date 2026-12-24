# What we found in D:\SteamLibrary\steamapps\common\rocketleague

D:\SteamLibrary\steamapps\common\rocketleague starts D:\SteamLibrary\steamapps\common\rocketleague\Binaries\Win64\RocketLeague.exe, so that's what we looked at.

RocketLeague.exe is a program for Windows, built for x86_64 (64-bit). Its internal names were removed (stripped), so most functions will have generated names.

Evidence ev_f8b7f4cae24b83de5a7318b3c00ccad547262245406c78422792d38b1e2cd0ea.

```json
{
  "architecture": "x86_64",
  "bits": 64,
  "dotnet_arch": null,
  "entry_point": "0x1417430d8",
  "format": "pe",
  "format_name": "PE (Windows)",
  "kind": "executable",
  "libraries": [
    "ADVAPI32.dll",
    "CRYPT32.dll",
    "GDI32.dll",
    "IMM32.dll",
    "IPHLPAPI.DLL",
    "KERNEL32.dll",
    "MSVCP140.dll",
    "OLEAUT32.dll",
    "SHELL32.dll",
    "USER32.dll",
    "VCRUNTIME140.dll",
    "VCRUNTIME140_1.dll",
    "WINMM.dll",
    "WS2_32.dll",
    "WSOCK32.dll",
    "api-ms-win-crt-convert-l1-1-0.dll",
    "api-ms-win-crt-environment-l1-1-0.dll",
    "api-ms-win-crt-filesystem-l1-1-0.dll",
    "api-ms-win-crt-heap-l1-1-0.dll",
    "api-ms-win-crt-locale-l1-1-0.dll",
    "api-ms-win-crt-math-l1-1-0.dll",
    "api-ms-win-crt-runtime-l1-1-0.dll",
    "api-ms-win-crt-stdio-l1-1-0.dll",
    "api-ms-win-crt-string-l1-1-0.dll",
    "api-ms-win-crt-time-l1-1-0.dll",
    "api-ms-win-crt-utility-l1-1-0.dll",
    "bcrypt.dll",
    "dbghelp.dll",
    "faultrep.dll",
    "ole32.dll",
    "steam_api64.dll",
    "EOSSDK-Win64-Shipping.dll"
  ],
  "next_steps": [
    {
      "tool": "core_overview_show",
      "why": "a one-page summary: sections, imports, counts"
    },
    {
      "tool": "native_functions_list",
      "why": "every function we found"
    },
    {
      "tool": "native_strings_find",
      "why": "find text the program shows or uses"
    },
    {
      "tool": "native_function_study",
      "why": "a full dossier on one function (start with main or the entry point)"
    },
    {
      "tool": "core_feature_find",
      "why": "follow a word you see in the app to the code behind it"
    },
    {
      "tool": "native_pe_resources_list",
      "why": "icons, version information and the manifest"
    }
  ],
  "operating_system": "Windows",
  "plain_english": "RocketLeague.exe is a program for Windows, built for x86_64 (64-bit). Its internal names were removed (stripped), so most functions will have generated names.",
  "recommended_toolsets": [
    "core",
    "native",
    "formats"
  ],
  "stripped": true,
  "symbol_table_stripped": true,
  "toolchain_hints": [
    {
      "category": "compiler",
      "evidence": "Rich header",
      "id": "msvc",
      "label": "Microsoft Visual C++ toolchain",
      "strength": "strong"
    }
  ]
}
```

## Ghidra

Deep mode: Ghidra has analysed D:\SteamLibrary\steamapps\common\rocketleague\Binaries\Win64\RocketLeague.exe (0 min), so decompiling it is quick.

## The game's own files

Folder: D:\SteamLibrary\steamapps\common\rocketleague

- Textures and pictures: 2 files, 1.4 MB. For example:
  - TAGame\Splash\PCConsole\Splash.bmp
  - Binaries\Win64\EasyAntiCheat\SplashScreen.png
- Settings and scripts: 116 files, 3.6 MB. For example:
  - TAGame\Language.ini
  - TAGame\Legal\PC\ToS\DEU.txt
  - TAGame\Legal\PC\SCT\DEU.txt
  - TAGame\Legal\PC\PrivacyPolicy\DEU.txt
  - TAGame\Legal\PC\PaymentServices\DEU.txt
  - TAGame\Legal\PC\EULA\CHN.txt
  - TAGame\Legal\PC\EULA\Legacy\DEU.txt
  - TAGame\Legal\PC\EpicEULA\DEU.txt
- Read-me and licence files: 1 files, 0.0 MB. For example:
  - Binaries\Win64\EasyAntiCheat\Licenses\Licenses.txt
