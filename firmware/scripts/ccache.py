"""Run the SCons compilers through ccache when it is available.

Covers project sources, the framework and libraries. The prefix goes into the
compile commands and not into CC/CXX, because the platforms set those after this
script has run. The ESP-IDF components configured by CMake pick up ccache via
`board_build.cmake_extra_args = -DCCACHE_ENABLE=1`.
"""

from shutil import which

Import("env")

ccache = which("ccache")


def prefix(compiler):
    """Evaluated for every command, when the platform has set the compiler"""

    def expand(target, source, env, for_signature):
        return "" if "ccache" in env.subst(f"${compiler}") else ccache

    return expand


if not ccache:
    print("ccache not found, building without it")
else:
    env.Replace(CCACHE_CC=prefix("CC"), CCACHE_CXX=prefix("CXX"))
    for command, compiler in (("CCCOM", "CC"), ("CXXCOM", "CXX"), ("ASPPCOM", "CC")):
        original = env[command]
        prefixed = original.replace(f"${compiler} ", f"$CCACHE_{compiler} ${compiler} ", 1)
        if prefixed == original:
            print(f"ccache not used for {command}: unexpected command {original}")
        env[command] = prefixed
