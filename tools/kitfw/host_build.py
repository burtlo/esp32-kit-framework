"""One persistent, incremental build of the real-LVGL host tests (tests/host).

The tests used to configure and build this project from scratch in a temporary folder each. A fixed
folder under build/ keeps the objects, so later runs rebuild only what changed. The build runs once
per test process; every target is built together so the tests share it.

The build is 32-bit by default, like the BOX-3's ESP32-S3. LVGL objects are full of pointers, so a
64-bit build fills the same 32 KiB LVGL pool at about half the inbox a BOX-3 can hold (inbox free:
5.9 KB on 64-bit, 15.7 KB on 32-bit, 12.6 KB measured on a BOX-3). KIT_HOST_TEST_BITS=64 builds
the old way, for a machine without a 32-bit compiler. macOS has no 32-bit compiler, so it
defaults to 64.

32-bit compilers: on Windows, MSYS2's mingw32 environment
(pacman -S mingw-w64-i686-gcc mingw-w64-i686-cmake mingw-w64-i686-ninja); on Linux, gcc-multilib
and g++-multilib.
"""
import os
import pathlib
import shutil
import subprocess
import sys
import threading


ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = ROOT / "tests/host"
BITS = os.environ.get("KIT_HOST_TEST_BITS", "64" if sys.platform == "darwin" else "32")
BUILD = ROOT / ("build/host-tests/kits32" if BITS == "32" else "build/host-tests/kits64")
MSYS2_MINGW32 = pathlib.Path(os.environ.get("KIT_MINGW32", r"C:\msys64\mingw32")) / "bin"
_lock = threading.Lock()
_built = False


def m32_links() -> bool:
    """Whether the C++ compiler links a 32-bit program (-m32), as on Linux with g++-multilib."""
    probe = subprocess.run(["sh", "-c", "printf 'int main(){}' | ${CXX:-c++} -m32 -x c++ - -o /dev/null"],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return probe.returncode == 0


def _toolchain() -> tuple[list[str], dict]:
    """CMake configure arguments and environment for the chosen pointer width."""
    env = dict(os.environ)
    if BITS != "32":
        return [], env
    if sys.platform == "win32":
        gcc = MSYS2_MINGW32 / "gcc.exe"
        if not gcc.is_file():
            raise RuntimeError(
                f"No 32-bit compiler at {MSYS2_MINGW32}. In MSYS2 run: pacman -S mingw-w64-i686-gcc "
                "mingw-w64-i686-cmake mingw-w64-i686-ninja (or set KIT_HOST_TEST_BITS=64).")
        env["PATH"] = str(MSYS2_MINGW32) + os.pathsep + env.get("PATH", "")
        # Static: the test binaries then run without the 32-bit runtime DLLs on PATH.
        return ["-G", "Ninja", f"-DCMAKE_C_COMPILER={MSYS2_MINGW32 / 'gcc.exe'}",
                f"-DCMAKE_CXX_COMPILER={MSYS2_MINGW32 / 'g++.exe'}",
                f"-DCMAKE_MAKE_PROGRAM={MSYS2_MINGW32 / 'ninja.exe'}", "-DCMAKE_EXE_LINKER_FLAGS=-static"], env
    if not m32_links():
        raise RuntimeError("The C++ compiler cannot build 32-bit (-m32). Install gcc-multilib and g++-multilib "
                           "(apt), or set KIT_HOST_TEST_BITS=64.")
    return ["-DCMAKE_C_FLAGS=-m32", "-DCMAKE_CXX_FLAGS=-m32", "-DCMAKE_EXE_LINKER_FLAGS=-m32"], env


def build_host_tests(testcase) -> pathlib.Path:
    """Configure and build all host test targets once, failing `testcase` with the output on error."""
    global _built
    with _lock:
        if not _built:
            from kitfw import fetch_lvgl
            fetch_lvgl.ensure()
            BUILD.mkdir(parents=True, exist_ok=True)
            try:
                configure, env = _toolchain()
            except RuntimeError as exc:
                testcase.fail(str(exc))
            cmake = shutil.which("cmake", path=env.get("PATH")) or "cmake"
            for command in ([cmake, "-S", str(SOURCE), "-B", str(BUILD), "-DCMAKE_BUILD_TYPE=Debug", *configure],
                            [cmake, "--build", str(BUILD), "-j", "8"]):
                result = subprocess.run(command, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                        env=env)
                testcase.assertEqual(result.returncode, 0, result.stdout)
            _built = True
    return BUILD


def host_test_binary(name: str) -> str:
    suffix = ".exe" if (BUILD / f"{name}.exe").is_file() else ""
    return str(BUILD / f"{name}{suffix}")
