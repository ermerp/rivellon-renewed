← [Documentation](../README.md)

# Building from source

Requirements: Visual Studio Build Tools 2022 (MSVC, x86), CMake ≥ 3.24. The game is 32-bit, so the build is always x86.

```
cmake -S . -B build -G "Visual Studio 17 2022" -A Win32
cmake --build build --config Release
```

Output: `build/Release/RivellonRenewed.asi`. Configuring fetches [MinHook](https://github.com/TsudaKageyu/minhook) v1.3.4 and [stb_truetype](https://github.com/nothings/stb) v1.28 (pinned commits in `CMakeLists.txt`) via CMake `FetchContent`.

Unit tests (no game needed):

```
ctest -C Release --test-dir build --output-on-failure
```

Release zip: `tools/release/New-Release.ps1`; its options, and everything else about working on the mod: [Developer workflow](workflow.md).
