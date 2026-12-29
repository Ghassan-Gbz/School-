#!/usr/bin/env bash
# ============================================================================
# Rebuild School-Management-System-Setup-1.0.0.exe on Linux (example used to
# build the setup file shipped in this repo). Needs internet once (PyPI /
# GitHub / npm) and: python3, pip, gcc, g++, make, unzip, curl.
#
#   ./installer/build-installer.sh
#
# Steps: 1) get Zig (PyPI "ziglang" wheel) -> cross-compile the Windows
# launcher (launcher/school-launcher.c) to installer/payload/School.exe
#        2) get NSIS resources (npm @ohos-ports/nsis-bin) + build a Linux
#           makensis from the official NSIS source (nsis-dev/nsis) if no
#           makensis is already installed
#        3) compile installer/School-Setup.nsi -> setup EXE in repo root
# On Windows the same build is just: install NSIS + Zig, then
#   zig cc -target x86_64-windows-gnu -O2 -s -Wl,--subsystem,windows -o installer\payload\School.exe launcher\school-launcher.c launcher\app.res -lws2_32
#   makensis installer\School-Setup.nsi
# ============================================================================
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
WORK="${TMPDIR:-/tmp}/school-build-tools"
mkdir -p "$WORK" installer/payload/app
echo "==> Work dir: $WORK"

# --- 0. stage payload app files ---------------------------------------------
cp app/index.html installer/payload/app/index.html
cp build/icon.ico installer/payload/app.ico

# --- 1. Zig compiler (PyPI wheel bundles the full Zig distribution) ----------
ZIG="$WORK/zigx/ziglang/zig"
if [ ! -x "$ZIG" ]; then
  echo "==> Downloading Zig (PyPI ziglang wheel)..."
  pip3 download ziglang --no-deps -d "$WORK/zigpkg" >/dev/null
  mkdir -p "$WORK/zigx"
  (cd "$WORK/zigx" && unzip -qo ../zigpkg/ziglang-*.whl)
  chmod +x "$ZIG"
fi
"$ZIG" version

# --- 2. NSIS resources (Include/Plugins/Stubs tree) --------------------------
if [ ! -d "$WORK/nsis-tree/Plugins" ]; then
  echo "==> Downloading NSIS resources (npm @ohos-ports/nsis-bin)..."
  curl -sL -o "$WORK/nsisbin.tgz" \
    "https://registry.npmjs.org/@ohos-ports/nsis-bin/-/nsis-bin-3.0.4-beta.0.tgz"
  mkdir -p "$WORK/nsis-tree"
  tar xzf "$WORK/nsisbin.tgz" -C "$WORK/nsis-tree" --strip-components=1
fi
# makensis looks for its data files in <prefix>/share/nsis:
if [ -w /usr/local/share ]; then
  ln -sfn "$WORK/nsis-tree" /usr/local/share/nsis
else
  export NSISDIR="$WORK/nsis-tree"
fi

# --- 3. makensis binary --------------------------------------------------------
if command -v makensis >/dev/null 2>&1; then
  MAKENSIS="$(command -v makensis)"
  echo "==> Using installed makensis: $MAKENSIS"
else
  echo "==> Building Linux makensis from official NSIS source (nsis-dev/nsis)..."
  pip3 install --user --break-system-packages -q scons 2>/dev/null \
    || pip3 install --user -q scons
  export PATH="$HOME/.local/bin:$PATH"

  # zlib (needed by makensis): build the small static lib from source,
  # unless the system already provides headers+lib.
  if [ ! -f /usr/include/zlib.h ] && [ ! -f "$WORK/zlib-install/include/zlib.h" ]; then
    curl -sL -o "$WORK/zlib.tgz" "https://codeload.github.com/madler/zlib/tar.gz/refs/tags/v1.3.1"
    mkdir -p "$WORK/zlibsrc"
    tar xzf "$WORK/zlib.tgz" -C "$WORK/zlibsrc" --strip-components=1
    (cd "$WORK/zlibsrc" && ./configure --prefix="$WORK/zlib-install" >/dev/null \
      && make -j4 >/dev/null && make install >/dev/null)
  fi
  ZLIB_INC="$WORK/zlib-install/include"; ZLIB_LIB="$WORK/zlib-install/lib"
  [ -d "$ZLIB_INC" ] || { ZLIB_INC="/usr/include"; ZLIB_LIB="/usr/lib/x86_64-linux-gnu"; }

  # fake Win32-zlib folder (only checked for existence; we build just makensis)
  mkdir -p "$WORK/zlibw32/lib"
  cp "$ZLIB_INC/zlib.h" "$ZLIB_INC/zconf.h" "$WORK/zlibw32/"
  [ -f "$ZLIB_LIB/libz.a" ] && cp "$ZLIB_LIB/libz.a" "$WORK/zlibw32/lib/libzdll.a" || true

  if [ ! -d "$WORK/nsis-310" ]; then
    curl -sL -o "$WORK/nsis-src.tgz" "https://codeload.github.com/nsis-dev/nsis/tar.gz/refs/tags/v310"
    tar xzf "$WORK/nsis-src.tgz" -C "$WORK"
  fi
  # Allow the POSIX build to continue without a Win32 zlib (stubs are not built):
  python3 - "$WORK/nsis-310/SCons/utils.py" <<'PY'
import pathlib, sys
p = pathlib.Path(sys.argv[1]); t = p.read_text()
old = "\t\tif not conf.CheckLibWithHeader(zlib, 'zlib.h', 'c'):\n\t\t\tprint('zlib (%s) is missing!' % (platform))\n\t\t\tExit(1)"
new = "\t\tif not conf.CheckLibWithHeader(zlib, 'zlib.h', 'c'):\n\t\t\tprint('zlib (%s) is missing! (patched: continuing, win32 targets unused)' % (platform))\n\t\t\tif platform != 'win32':\n\t\t\t\tExit(1)"
if old in t:
    p.write_text(t.replace(old, new)); print("patched SCons/utils.py")
PY
  (cd "$WORK/nsis-310" && scons makensis UNICODE=yes \
     ZLIB_W32="$WORK/zlibw32" \
     APPEND_CPPPATH="$ZLIB_INC" APPEND_LIBPATH="$ZLIB_LIB" -j4)
  MAKENSIS="$WORK/nsis-310/build/urelease/makensis/makensis"
fi
"$MAKENSIS" -VERSION || true

# --- 4. compile Windows launcher ----------------------------------------------
echo "==> Compiling launcher (Windows x64)..."
(cd launcher && "$ZIG" rc /fo app.res app.rc)
"$ZIG" cc -target x86_64-windows-gnu -O2 -s -Wl,--subsystem,windows \
  -o installer/payload/School.exe launcher/school-launcher.c launcher/app.res -lws2_32
rm -f launcher/app.res

# --- 5. compile installer -------------------------------------------------------
echo "==> Compiling setup EXE..."
rm -f School-Management-System-Setup-1.0.0.exe
"$MAKENSIS" -V2 installer/School-Setup.nsi
ls -lh School-Management-System-Setup-1.0.0.exe
echo "DONE: School-Management-System-Setup-1.0.0.exe is ready in the repo root."
