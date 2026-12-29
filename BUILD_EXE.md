# Building the Windows EXE setup file

The ready-made setup file is already in this repo:

> **`School-Management-System-Setup-1.0.0.exe`** (repo root, ~378 KB)

Double-click it on a Windows 10/11 PC, Next → Install → Finish. It installs
per-user (no administrator password needed), creates Desktop + Start Menu
shortcuts and an Add/Remove Programs entry. First login:
**username `admin`, password `admin`** — change it in Settings → Security.

There are two complete ways to build the setup EXE from this repo. Both ship
the **identical app** (`app/index.html` = the original
`School-Management-System1_0upgrade.html`, byte-for-byte, all features).

---

## Option A — Prebuilt NSIS setup (the file in this repo)

Architecture:

```
School-Management-System-Setup-1.0.0.exe      (NSIS installer, LZMA)
  └─ %LOCALAPPDATA%\Programs\School Management System\
       School.exe        ← small Win32 launcher (launcher/school-launcher.c)
       app\index.html    ← the complete app (all features)
       app.ico, uninstall.exe
```

`School.exe` serves the app on `http://127.0.0.1:23197/` and opens it in a
Chrome/Edge `--app` window with the app's own profile folder:

```
%LOCALAPPDATA%\SchoolManagementSystem\BrowserProfile     ← ALL school data
```

Reinstalling/upgrading (and even uninstalling) never deletes that folder, so
records are safe. Using the app instead of a browser tab keeps every browser
feature the app uses: camera photos & barcode scanning (`getUserMedia` +
`BarcodeDetector`), folder backup (`showDirectoryPicker`), native printing,
CSV/JSON downloads and WhatsApp buttons.

### Rebuild Option A

**On Linux** (one command — downloads Zig + NSIS source once, then builds):

```bash
./installer/build-installer.sh
```

**On Windows**, install [NSIS 3.x](https://nsis.sourceforge.io) and
[Zig](https://ziglang.org), then from the repo root:

```bat
cd launcher && zig rc /fo app.res app.rc && cd ..
zig cc -target x86_64-windows-gnu -O2 -s -Wl,--subsystem,windows ^
  -o installer\payload\School.exe launcher\school-launcher.c launcher\app.res -lws2_32
copy app\index.html installer\payload\app\index.html
copy build\icon.ico installer\payload\app.ico
makensis installer\School-Setup.nsi
```

Output: `School-Management-System-Setup-1.0.0.exe` in the repo root.
(With a C compiler instead of Zig — MSVC/MinGW — compile
`launcher/school-launcher.c` the normal way with `-lws2_32` and the same
`app.res`; the result is identical.)

If you only change `app/index.html`, you don't need to recompile the
launcher: copy the new file to `installer\payload\app\` and re-run makensis.

---

## Option B — Standalone Electron desktop app (true .exe application)

`main.js` + `package.json` wrap the same app in Electron and build a
standard NSIS installer (~80 MB) with `electron-builder`. The app then runs
as a normal Windows program with its data in
`%APPDATA%\School Management System`.

**Easiest — GitHub Actions (Windows runner builds it for you):**

1. Push this repo to GitHub (already done for `Ghassan-Gbz/School-`).
2. Open the repo → **Actions** → **Build Windows EXE setup** → **Run workflow**.
3. Download `School-Management-System-Windows-Setup` artifact →
   `School Management System-Setup-1.0.0.exe`.

(Pushing a `v*` tag builds again and attaches the EXE to a GitHub Release.)

**On your own Windows PC:**

```bat
npm install
npm run build:win
:: output: release\School Management System-Setup-1.0.0.exe
```

> Note: Options A and B store data in different places (different browser
> profiles). Use **Settings → Backup** (JSON download) in one build and
> **Restore** in the other if you ever switch between them.

---

## Files map

| File | Purpose |
|---|---|
| `School-Management-System1_0upgrade.html` | Original app (untouched source) |
| `app/index.html` | Copy of the app used by both installers |
| `School-Management-System-Setup-1.0.0.exe` | **Ready setup file (Option A)** |
| `installer/School-Setup.nsi` | NSIS installer script (Option A) |
| `launcher/school-launcher.c` + `app.rc` | Windows launcher + icon/version |
| `installer/build-installer.sh` | One-command Linux rebuild (Option A) |
| `main.js`, `package.json` | Electron app + installer config (Option B) |
| `.github/workflows/build-windows-exe.yml` | GitHub Actions EXE build (Option B) |
| `build/icon.ico`, `build/icon.png` | App icon |
