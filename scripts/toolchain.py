#!/usr/bin/env python3
"""Build and verify the Windows GCC toolchain bundled with Jik releases."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile
from typing import BinaryIO
import urllib.request
import zipfile


# Keep the bootstrap download and the files selected for a Jik release separate
# from the implementation.  The manifest makes toolchain upgrades auditable.
REPO_ROOT = Path(__file__).resolve().parent.parent
MANIFEST_PATH = Path(__file__).with_name("toolchain-manifest.json")
SOURCES_PATH = Path(__file__).with_name("toolchain-sources.json")


def load_manifest() -> dict:
    """Load the pinned bootstrap-toolchain and staging configuration."""
    with MANIFEST_PATH.open(encoding="utf-8") as file:
        return json.load(file)


def stream_sha256(file: BinaryIO) -> str:
    """Hash a file or ZIP member without loading the entire archive into memory."""
    digest = hashlib.sha256()
    for chunk in iter(lambda: file.read(1024 * 1024), b""):
        digest.update(chunk)
    return digest.hexdigest()


def sha256(path: Path) -> str:
    with path.open("rb") as file:
        return stream_sha256(file)


def download_archive(package: dict, cache_dir: Path) -> Path:
    """Return a checksum-verified binary or source archive, downloading it if needed."""
    cache_dir.mkdir(parents=True, exist_ok=True)
    archive = cache_dir / package["archive_name"]
    expected_hash = package["sha256"].lower()

    # A verified cached archive avoids another download.  Never trust an
    # existing cache entry merely because its filename matches.
    if archive.exists() and sha256(archive) == expected_hash:
        return archive

    # Download to a sibling temporary file so a partial download is never used
    # as the cached archive.
    temporary = archive.with_suffix(archive.suffix + ".part")
    temporary.unlink(missing_ok=True)
    print(f"Downloading {package['url']}")
    try:
        with urllib.request.urlopen(package["url"], timeout=120) as response, temporary.open("wb") as output:
            shutil.copyfileobj(response, output)
        actual_hash = sha256(temporary)
        if actual_hash != expected_hash:
            raise RuntimeError(
                f"SHA-256 mismatch for {archive.name}: expected {expected_hash}, got {actual_hash}."
            )
        temporary.replace(archive)
    finally:
        temporary.unlink(missing_ok=True)
    return archive


def extract_archive(archive: Path, temporary_dir: Path) -> None:
    """Extract a bootstrap or release archive into a fresh directory."""
    with zipfile.ZipFile(archive) as bundle:
        root = temporary_dir.resolve()
        for member in bundle.infolist():
            target = (temporary_dir / member.filename).resolve()
            if target != root and root not in target.parents:
                raise RuntimeError(f"Archive contains an unsafe path: {member.filename}")
        bundle.extractall(temporary_dir)


def source_packages(manifest: dict) -> list[dict]:
    catalog = json.loads(SOURCES_PATH.read_text(encoding="utf-8"))
    if catalog["bootstrap_sha256"] != manifest["bootstrap"]["sha256"]:
        raise RuntimeError("Review toolchain sources and notices for the new WinLibs build.")
    if not catalog["sources"] or any(not item["notices"] for item in catalog["sources"]):
        raise RuntimeError("Missing toolchain source or license entries")
    return catalog["sources"]


def collect_notices(archive: Path, package: dict, destination: Path) -> None:
    """Read only the listed files beneath the archive's top-level source directory."""
    pending = set(package["notices"])

    def save(name: str, data: bytes) -> None:
        if not data.strip():
            raise RuntimeError(f"Empty notice in {archive.name}: {name}")
        path = destination / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        pending.remove(name)

    if archive.suffix == ".zip":
        with zipfile.ZipFile(archive) as bundle:
            for entry in bundle.infolist():
                name = entry.filename.partition("/")[2]
                if name in pending:
                    save(name, bundle.read(entry))
    else:
        with tarfile.open(archive) as tar:
            for member in tar:
                name = member.name.partition("/")[2]
                if name in pending and member.isfile():
                    save(name, tar.extractfile(member).read())
                    if not pending:
                        break
    if pending:
        raise RuntimeError(f"Missing notices in {archive.name}: {sorted(pending)}")


def stage_sources(manifest: dict, cache: Path, licenses: Path, output: Path | None) -> None:
    """Ship notices with GCC and the original source archives alongside the release."""
    packages = source_packages(manifest)
    archives = []
    for package in packages:
        archive = download_archive(package, cache)
        collect_notices(archive, package, licenses / package["name"])
        archives.append(archive)
    shutil.copy2(SOURCES_PATH, licenses)
    readme = Path(__file__).with_name("toolchain-notices.txt")
    shutil.copy2(readme, licenses)
    if output is not None:
        # The inputs are already compressed. Preserve each archive byte for byte.
        with zipfile.ZipFile(output, "w") as bundle:
            for path in [*archives, readme, licenses / "version_info.txt"]:
                bundle.write(path, path.name)
            for path in [readme, SOURCES_PATH, MANIFEST_PATH, Path(__file__)]:
                bundle.write(path, f"jik/scripts/{path.name}")
            bundle.write(REPO_ROOT / "LICENSE", "jik/LICENSE")
        with zipfile.ZipFile(output) as bundle:
            for package in packages:
                name = package["archive_name"]
                with bundle.open(name) as member:
                    if stream_sha256(member) != package["sha256"]:
                        raise RuntimeError(f"Incorrect source archive in {output}: {name}")
        print(f"Created and verified {output}")


def verify_notices(toolchain_root: Path) -> None:
    licenses = toolchain_root / "LICENSES"
    if (licenses / SOURCES_PATH.name).read_text(encoding="utf-8") != SOURCES_PATH.read_text(encoding="utf-8"):
        raise RuntimeError("Packaged source manifest does not match the pinned toolchain")
    required = [licenses / "toolchain-notices.txt", licenses / "version_info.txt"]
    for package in source_packages(load_manifest()):
        required.extend(licenses / package["name"] / name for name in package["notices"])
    for notice in required:
        if not notice.is_file() or not notice.read_bytes().strip():
            raise RuntimeError(f"Missing or empty toolchain notice: {notice}")


def stage_toolchain(destination: Path, cache_dir: Path, sources_archive: Path | None = None) -> None:
    """Assemble a new toolchain directory without replacing existing files."""
    if destination.exists():
        raise RuntimeError(f"Destination already exists: {destination}. Choose a new directory.")
    manifest = load_manifest()
    bootstrap = manifest["bootstrap"]
    archive = download_archive(bootstrap, cache_dir)

    with tempfile.TemporaryDirectory(prefix="jik-toolchain-") as temporary:
        extract_archive(archive, Path(temporary))
        source = Path(temporary) / bootstrap["extracted_directory"]
        for relative in [*manifest["trees"], *manifest["files"], "version_info.txt"]:
            if not (source / relative).exists():
                raise RuntimeError(f"Required upstream path is missing: {relative}")

        destination.mkdir(parents=True)
        ignore = shutil.ignore_patterns(*manifest["exclude_from_trees"])
        for tree in manifest["trees"]:
            shutil.copytree(source / tree, destination / tree, ignore=ignore)
        for relative in manifest["files"]:
            target = destination / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source / relative, target)

        licenses = destination / "LICENSES"
        licenses.mkdir()
        shutil.copy2(source / "version_info.txt", licenses)

    stage_sources(manifest, cache_dir / "sources", licenses, sources_archive)

    # Record the exact bootstrap used to assemble this curated toolchain.
    metadata = {
        "format": manifest["format"],
        "target": manifest["target"],
        "bootstrap": {key: bootstrap[key] for key in ("name", "version", "sha256")},
    }
    (destination / "toolchain.json").write_text(json.dumps(metadata, indent=2) + "\n", encoding="utf-8")
    print(f"Staged toolchain: {destination}")


def verification_environment(workspace: Path) -> dict[str, str]:
    """Keep host compilers, DLLs, search paths and JIK_CC out of the smoke tests."""
    if os.name != "nt":
        raise RuntimeError("The bundled toolchain must be verified on Windows.")
    system = Path(os.environ["SystemRoot"])
    return {
        "SystemRoot": str(system),
        "WINDIR": str(system),
        "COMSPEC": str(system / "System32" / "cmd.exe"),
        "PATH": os.pathsep.join([str(system / "System32"), str(system)]),
        "TEMP": str(workspace),
        "TMP": str(workspace),
    }


def verify_release(release_root: Path) -> None:
    """Check compiler discovery and run shipped examples from outside the installation."""
    release_root = release_root.resolve()
    jik = release_root / "jik.exe"
    gcc = release_root / "toolchain" / "bin" / "gcc.exe"
    for executable in (jik, gcc):
        if not executable.is_file():
            raise RuntimeError(f"Release executable is missing: {executable}")
    verify_notices(release_root / "toolchain")

    with tempfile.TemporaryDirectory(prefix="jik release test ") as temporary:
        work = Path(temporary)
        environment = verification_environment(work)

        def run(*command: str | Path) -> str:
            result = subprocess.run(
                command, cwd=work, env=environment, check=True, stdout=subprocess.PIPE, text=True
            )
            return result.stdout

        settings = dict(line.split("=", 1) for line in run(jik, "env").splitlines() if "=" in line)
        expected = {
            "cc": str(gcc),
            "cc_target": load_manifest()["target"],
            "cc_profile": "windows-x64-mingw",
        }
        for key, value in expected.items():
            if settings.get(key) != value:
                raise RuntimeError(f"Expected {key}={value}, got {settings.get(key)!r}")

        examples = release_root / "examples"
        if run(jik, "run", examples / "hello.jik").strip() != "Hello, world!":
            raise RuntimeError("Unexpected output from hello.jik")
        if ", 0 failed," not in run(jik, "run", examples / "testing_demo.jik"):
            raise RuntimeError("Standard library example failed")
        program = work / "ffi demo.exe"
        run(jik, "build", examples / "ffi_demo.jik", "--release", "--out", program)
        if "point x = 3.5" not in run(program).splitlines():
            raise RuntimeError("Unexpected output from the compiled FFI example")
    print("Bundled release verification passed.")


def verify_archive(archive: Path) -> None:
    """Check the actual ZIP after relocating it to a path containing spaces."""
    with tempfile.TemporaryDirectory(prefix="jik standalone ") as temporary:
        root = Path(temporary)
        extract_archive(archive, root)
        verify_release(root)


def main() -> None:
    """Parse CLI commands and dispatch to the requested staging or verification task."""
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)

    stage = commands.add_parser("stage", help="assemble the bundled Windows toolchain")
    stage.add_argument("--destination", type=Path, required=True, help="new directory to create")
    stage.add_argument("--cache-dir", type=Path, default=REPO_ROOT / ".cache" / "toolchain")
    stage.add_argument("--sources-archive", type=Path, help="write the companion source ZIP")
    release = commands.add_parser("verify-release", help="test a standalone Windows release ZIP")
    release.add_argument("--archive", type=Path, required=True)

    args = parser.parse_args()
    if args.command == "stage":
        stage_toolchain(args.destination, args.cache_dir, args.sources_archive)
    else:
        verify_archive(args.archive)


if __name__ == "__main__":
    try:
        main()
    except (OSError, RuntimeError, subprocess.CalledProcessError, zipfile.BadZipFile, tarfile.TarError) as error:
        # Present expected operational failures consistently to CLI callers.
        print(f"toolchain: {error}", file=sys.stderr)
        sys.exit(1)
