param(
    [string]$QtPrefix = $env:Qt6_DIR
)

$ErrorActionPreference = "Stop"
$argsList = @("--preset", "windows-msvc")
if ($QtPrefix) {
    $argsList += "-DCMAKE_PREFIX_PATH=$QtPrefix"
}

cmake @argsList
cmake --build build/windows-msvc --config Release
ctest --test-dir build/windows-msvc -C Release --output-on-failure
