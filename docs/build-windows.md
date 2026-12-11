# Building the Windows package on a Windows machine

The GitHub release workflow does this on `windows-latest`; these steps reproduce
it locally, for the times when the Actions minutes are not available.

## One-time setup

1. **Visual Studio Build Tools 2022** with the *Desktop development with C++*
   workload (MSVC x64, Windows SDK). The free Build Tools are enough, the full
   IDE is not needed.
2. **CMake** 3.22 or newer, **Git**, and **NSIS** (makensis).
3. The Visual Studio environment is picked up by CMake; run the commands from a
   normal shell.

## Build

```powershell
git clone https://github.com/ltillegal/ludensscope.git
cd ludensscope
git checkout release/1.3.32

cmake -S . -B build -G "Visual Studio 17 2022" -A x64 ^
  -DLUDENSCOPE_VERSION=1.3.32 -DLUDENSCOPE_COPY_PLUGIN=OFF
cmake --build build --config Release --parallel 4
```

## Package

```powershell
powershell -ExecutionPolicy Bypass -File scripts\package-windows.ps1 1.3.32
```

The installer lands in the repository root as `LudensScope-windows.exe`.
