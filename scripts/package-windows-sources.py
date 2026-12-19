# SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
"""Build redistribution files from the actual Windows staging directory and MSYS2 database."""
from concurrent.futures import ThreadPoolExecutor
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tarfile
import zipfile

DIST = Path("chiaki-ng-Win")
LICENSES = DIST / "LICENSES"
SOURCE = Path("windows-sources")
REPO = "https://github.com/" + os.environ.get("GITHUB_REPOSITORY", "ruhui12621-hub/chiaki-ng-controller")


def git(path, *args):
    return subprocess.check_output(["git", "-C", str(path), *args], text=True).strip()


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes((text + "\n").encode("utf-8"))


def notices(root, name):
    target = LICENSES / name
    target.mkdir(parents=True, exist_ok=True)
    for file in root.iterdir():
        if file.is_file() and file.name.lower().startswith(("licen", "copying", "copyright", "notice", "authors")):
            shutil.copyfile(file, target / file.name)
    if not any(target.iterdir()):
        raise RuntimeError(f"No license found for {name}")


def archive_git(path, name):
    # git archive excludes the checkout's credentials, untracked files and build products.
    revision = git(path, "rev-parse", "HEAD")
    target = SOURCE / f"{name}.tar.gz"
    git(path, "archive", "--format=tar.gz", f"--output={target.resolve().as_posix()}",
        f"--prefix={name}/", revision)
    return f"{name}  {revision}"


def upstream_source(name, project, ref):
    url = f"https://codeload.github.com/{project}/tar.gz/{ref}"
    path = SOURCE / f"{name}.tar.gz"
    subprocess.run(["curl", "-fsSL", "--retry", "4", "--max-time", "300",
                    "-o", str(path), url], check=True)
    # Only copy top-level notices, avoiding arbitrary extraction from the archive.
    with tarfile.open(path, "r|gz") as archive:
        for member in archive:
            parts = member.name.split("/")[1:]
            if not member.isfile() or not parts or member.size > 4000000:
                continue
            if len(parts) == 1 and parts[0].lower().startswith(("licen", "copying", "notice", "copyright")):
                pass
            elif len(parts) != 2 or parts[0] != "LICENSES":
                continue
            if not re.fullmatch(r"[A-Za-z0-9_+.-]+", parts[-1]) or parts[-1] in (".", ".."):
                continue
            folder = LICENSES / name
            folder.mkdir(parents=True, exist_ok=True)
            (folder / parts[-1]).write_bytes(archive.extractfile(member).read())
    return f"{name}  {url}"


def fields(path):
    result = {}
    for block in path.read_text(encoding="utf-8").split("\n\n"):
        lines = block.splitlines()
        if lines:
            result[lines[0].strip("%")] = lines[1:]
    return result


def fetch_recipe(url):
    # Include the exact MSYS2 package sources and downstream patches,
    # even when the archive also contains the full upstream source.
    name = url.rsplit("/", 1)[1]
    if not re.fullmatch(r"[A-Za-z0-9._+~-]+", name):
        raise ValueError(name)
    dest = SOURCE / name
    subprocess.run(["curl", "-fsSL", "--retry", "4", "--max-time", "300",
                    "-o", str(dest), url], check=True)
    with dest.open("rb") as source:
        if source.read(4) != bytes.fromhex("28 b5 2f fd"):
            raise RuntimeError(f"Invalid source archive: {name}")


def msys_packages(prefix, database):
    # Qt deployment also puts DLLs in plugins and QML subdirectories.
    dlls = {file.name.lower() for file in DIST.rglob("*.dll")}
    other = {"sdl2.dll", "sdl3.dll", "libhidapi.dll", "libcpp-steam-tools.dll"}
    other.update(d for d in dlls if d.startswith(("avcodec-", "avformat-", "avutil-", "swresample-", "libplacebo-")))
    remaining = dlls - other
    records = []
    versions = {}
    owners = {}
    recipes = set()
    for desc in sorted(database.glob("*/desc")):
        info = fields(desc)
        pkg = info["NAME"][0]
        if not pkg.startswith("mingw-w64-ucrt-x86_64-"):
            continue
        files = fields(desc.parent / "files").get("FILES", [])
        matches = {Path(f).name.lower() for f in files if f.lower().endswith(".dll")} & remaining
        if not matches:
            continue
        base = info.get("BASE", [pkg.replace("ucrt-x86_64-", "")])[0]
        ver = info["VERSION"][0]
        versions[base] = ver.split(":")[-1].rsplit("-", 1)[0]
        for dll in matches:
            owners[dll] = pkg
        url = f"https://mirror.msys2.org/mingw/sources/{base}-{ver.split(':')[-1]}.src.tar.zst"
        recipes.add(url)
        records.extend([f"{pkg} {ver}  {' '.join(info.get('LICENSE', []))}",
                        f"  https://packages.msys2.org/packages/{pkg}", f"  {url}",
                        "  " + ", ".join(sorted(matches))])
    unknown = remaining - owners.keys()
    if unknown:
        raise RuntimeError(f"Unidentified DLLs: {sorted(unknown)}")
    # Some split packages install notices under a sibling package's name.
    shutil.copytree(prefix / "share/licenses", LICENSES / "MSYS2")
    if not recipes:
        raise RuntimeError("No MSYS2 source packages found")
    write(SOURCE / "MSYS2-packages.txt", "\n".join(records))
    with ThreadPoolExecutor(max_workers=5) as pool:
        list(pool.map(fetch_recipe, sorted(recipes)))
    return versions, records


def main():
    prefix, database = map(Path, sys.argv[1:])
    sha = git(".", "rev-parse", "HEAD")
    assert sha == os.environ["GITHUB_SHA"]
    SOURCE.mkdir()
    shutil.copytree("LICENSES", LICENSES)
    for name in ("COPYING", "MODIFICATIONS.txt"):
        shutil.copyfile(name, DIST / name)
    manifest = [archive_git(".", "chiaki-ng")]
    for name in ("cpp-steam-tools", "curl", "nanopb", "jerasure", "gf-complete"):
        path = Path("third-party") / name
        notices(path, name)
        manifest.append(archive_git(path, name))
    for name in ("libplacebo", "hidapi"):
        notices(Path(name), name)
        manifest.append(archive_git(name, name))
        for line in git(name, "submodule", "status", "--recursive").splitlines():
            if not line.startswith("-"):
                sub = line.split()[1]
                manifest.append(archive_git(Path(name) / sub, name + "-" + sub.replace("/", "-")))
    for pattern in ("SDL3-*.tar.gz", "sdl2-compat-*.tar.gz"):
        path, = Path(".").glob(pattern)
        notices(Path(path.name[:-7]), path.name[:-7])
        shutil.copyfile(path, SOURCE / path.name)
        manifest.append(path.name)
    notices(Path("ffmpeg-src"), "FFmpeg")
    shutil.copytree("nv-headers/include/ffnvcodec", LICENSES / "nv-codec-headers")
    for name in ("FFmpeg", "nv-codec-headers"):
        shutil.copyfile(name + ".tar.gz", SOURCE / (name + ".tar.gz"))
        manifest.append(name + ".tar.gz (see scripts/build-controller-ffmpeg.sh for revisions and patch)")
    versions, records = msys_packages(prefix, database)
    for name, project, ref in [
        ("OpenSSL", "openssl/openssl", "openssl-" + versions["mingw-w64-openssl"]),
        *[(module, "qt/" + module, "v" + versions["mingw-w64-qt6-" + module[2:]])
          for module in ("qtbase", "qtdeclarative", "qtsvg")],
    ]:
        print("Collecting", project, ref, flush=True)
        manifest.append(upstream_source(name, project, ref))
    for name in ("OpenSSL", "qtbase", "qtdeclarative", "qtsvg", "FFmpeg"):
        if not (LICENSES / name).is_dir():
            raise RuntimeError("Missing licenses for " + name)

    # A rebuild of the same commit can resolve different dependency versions.
    build = os.environ["GITHUB_RUN_ID"] + "-" + os.environ["GITHUB_RUN_ATTEMPT"]
    archive = f"chiaki-ng-windows-source-{sha}-{build}.zip"
    write(DIST / "SOURCE.txt", f"""Unofficial Windows build by ruhui12621-hub
Commit: {REPO}/tree/{sha}
Source archive: {archive}
Download the windows-source artifact at {REPO}/actions/runs/{os.environ["GITHUB_RUN_ID"]}
License: see COPYING, including the additional OpenSSL permission.
Changes: see MODIFICATIONS.txt. Third-party terms: see THIRD-PARTY-NOTICES.txt.

To build from Git, clone {REPO}.git, check out {sha}
and run git submodule update --init --recursive.
Follow .github/workflows/build-msys2.yml in that checkout.
The archive contains separate source tarballs. For a local source tree,
extract chiaki-ng.tar.gz, then extract the five Windows submodules
(cpp-steam-tools, curl, nanopb, jerasure, gf-complete) into chiaki-ng/third-party/.
Use the included dependency sources and MSYS2 package versions for this build.
The .src.tar.zst files include MSYS2 packages and downstream patches.
Use tar --zstd -xf on each package and follow its PKGBUILD.
SHA256SUMS in the source ZIP lists the included files.

""" + "\n".join(manifest))
    write(DIST / "THIRD-PARTY-NOTICES.txt", """Third-party software in the Windows build

The original copyright and license texts are in LICENSES/. See SOURCE.txt
for application and library sources. FFmpeg is built as shared libraries under LGPL v2.1 or later.
Qt is distributed as dynamically linked libraries. You may replace them
with compatible versions and debug your modifications under their licenses.
OpenSSL is provided under its own terms. See also the permission in COPYING.
SDL3, sdl2-compat, HIDAPI, libplacebo and the Windows submodules have
separate notice directories. MSYS2 notices include build-time packages
as well as deployed libraries. The inventory below lists runtime packages
by DLL name, the package page, and the versioned MSYS2 source package.
For split packages, consult the base package's build recipe and source URLs.

""" + "\n".join(records))
    for name in ("SOURCE.txt", "THIRD-PARTY-NOTICES.txt", "COPYING", "MODIFICATIONS.txt"):
        shutil.copyfile(DIST / name, SOURCE / name)
    sums = []
    for path in sorted(SOURCE.iterdir()):
        sums.append(hashlib.sha256(path.read_bytes()).hexdigest() + "  " + path.name)
    write(SOURCE / "SHA256SUMS", "\n".join(sums))
    with zipfile.ZipFile(archive, "w") as output:
        for path in sorted(SOURCE.iterdir()):
            output.write(path, path.name)


if __name__ == "__main__":
    main()
