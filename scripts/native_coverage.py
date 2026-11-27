"""Ensure the coverage runtime is linked into the native test executable."""

Import("env")  # noqa: F821 - provided by PlatformIO/SCons

if env["PIOENV"] == "native_coverage":
    env.Append(LINKFLAGS=["--coverage"])
