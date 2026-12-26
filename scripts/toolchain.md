# Windows toolchain maintenance

Jik's standalone Windows ZIP includes a subset of WinLibs GCC for
`x86_64-w64-mingw32`. See [Release builds](../docs/development.md#release-builds)
for the commands to build, stage and verify the bundle.

## What goes into the bundle

[toolchain.py](toolchain.py) downloads the WinLibs archive pinned in the
[binary manifest](toolchain-manifest.json) and copies the listed files and
directories into `toolchain/`. It keeps the GCC and MinGW C headers and
skips Windows IDL files.

GCC finds the assembler and linker in `toolchain/x86_64-w64-mingw32/bin/`.
Keep their DLLs in that directory even when another copy ships with GCC.
For additional native tools, import libraries or link-time optimization,
select a full toolchain with `--cc` or `JIK_CC`.

## Sources and notices

The [source manifest](toolchain-sources.json) pins the source archives and
lists the notices to extract from each one. Staging downloads the WinLibs
binary archive into `.cache/toolchain/` and about 177 MiB of sources into
`.cache/toolchain/sources/` on first use. The script checks each archive's
SHA-256 before reusing it, including when staging a local checkout.

The standalone ZIP includes the extracted notices, the source manifest,
WinLibs' `version_info.txt` and [toolchain-notices.txt](toolchain-notices.txt)
under `toolchain/LICENSES/`. The script also verifies the SHA-256 digests
of the source archives inside the finished companion ZIP.

The [release workflow](../.github/workflows/release.yml) publishes
`jik-<tag>-toolchain-sources.zip` beside the standalone ZIP and links it in
the release notes. Keep the source ZIP available for as long as the binary
is offered.

## How release verification works

Both checks limit `PATH` to Windows system directories. A failure in either
check stops the release before upload.

1. **Test with bundled GCC.** After creating the standard ZIP, the
   [Makefile](../Makefile) stages GCC in `release/toolchain/` and reruns
   `test/jik/tests.jik` with the staged stage-2 compiler. The test runner
   lives in a temporary directory, so Make sets `JIK_CC` to the absolute
   path of the bundled GCC for tests that invoke C directly.
2. **Check automatic discovery.** `verify-release` extracts the standalone
   ZIP to a temporary path containing spaces, checks the notices and runs
   Jik from a separate directory without a `JIK_CC` override. It checks the
   compiler path, target and profile reported by `jik env`, runs the hello
   and testing examples, then builds the FFI example with `--release` and
   runs it.

## Upgrading WinLibs

1. Update the binary manifest and review the selected files, including
   versioned GCC paths and the versions of the shipped DLLs.
2. Review the corresponding source archives, license files, build recipes
   and patches. Update the source manifest and notices. Staging rejects a
   `bootstrap_sha256` that differs from the WinLibs ZIP digest in the binary
   manifest.
3. Run the [Windows release build](../docs/development.md#release-builds)
   with `BUNDLE_TOOLCHAIN=1` to exercise both checks and verify the source ZIP.

### WinLibs 16.2.0 UCRT r1

WinLibs does not record the exact recipe commit used to build the binaries.
The pinned recipe snapshot follows the
[WinLibs release](https://github.com/brechtsanders/winlibs_mingw/releases/tag/16.2.0posix-14.0.0-ucrt-r1)
by one commit. The
[changes since publication](https://github.com/brechtsanders/winlibs_recipes/compare/ddb23fa6bcdb99dbb143e93c08ba8f479c524d37...a046f0e9bb29fc8ed8598a09a212718e1a62bcf1)
affect only GDB, libmcfp, libmpdclient and Double Commander, all excluded from
the Jik bundle. Binutils 2.47 includes the date `20260726` in `bfd/version.h`,
which matches the bundled linker's version.
