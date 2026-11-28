# Building GoldSrc Sprite Studio

## Prerequisites
- C++20 compiler (GCC 11+, Clang 14+, MSVC 2022+, or Apple Clang 14+)
- CMake 3.21+
- Ninja (recommended) or platform generator
- Qt 6.2+ (`Core`, `Gui`, `Widgets`, `Svg`, `Concurrent`, `Test`)

## Linux (Debian / Ubuntu)
```bash
sudo apt-get install cmake ninja-build g++ qt6-base-dev qt6-svg-dev libgl1-mesa-dev
./scripts/build-linux.sh
```

## FreeBSD
```sh
pkg install cmake ninja qt6-base qt6-svg
./scripts/build-freebsd.sh
```

## macOS (Homebrew)
```bash
brew install cmake ninja qt@6
./scripts/build-macos.sh
```

## Windows (MSVC + Qt 6)
Open a Visual Studio 2022 Developer PowerShell with Qt 6 on `CMAKE_PREFIX_PATH` and run:
```powershell
./scripts/build-windows.ps1 -QtPrefix "C:\Qt\6.7.2\msvc2022_64"
```
