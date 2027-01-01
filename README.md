# School Management System – Windows Desktop App

The School Management System is packaged as a Windows desktop application (Electron).
It works fully **offline**: students, fees, attendance, exams, reports, books, ID cards and
backups all run on the PC, and data is stored on that computer.

## Install on a Windows PC (end users)

1. Go to the repository's **Releases** page and download
   `School-Management-System-Setup-<version>.exe` (installer) **or**
   `School-Management-System-Portable-<version>.exe` (no installation needed).
2. Run the Setup file and follow the steps. It installs for the current user, so no
   administrator rights are needed. Desktop and Start-menu shortcuts are created.
3. Open **School Management System**. First-time login: username `admin`, password `admin`.
   Change the password right away from **Settings**.

Uninstalling keeps the school data. To remove data as well, delete the folder
`%APPDATA%\School Management System` after uninstalling.

## Features (same as the web edition)

- Student admission (normal, bulk CSV import, printable admission forms), profiles, class-wise strength
- Fee management: monthly fee generation, vouchers, receipts, daily collection, defaulters, advances, fee cards
- Attendance (barcode and manual), staff attendance, reports
- Exams, marks entry, results, position holders, DMC / mark sheets, grade certificates, promotions
- Teacher and staff management, salary generation and payments, timetables
- Book management (inventory, issue, returns, reports), expenses, financial desk
- ID cards and barcodes, parent contact directory, WhatsApp shortcuts
- Smart alerts, backup and restore, settings, Urdu and English help

## Developer guide

Requirements: Node.js 20+ and Windows (to build the Windows installer).

```bash
npm install          # installs Electron and electron-builder
npm start            # run the desktop app locally
npm run dist:win     # build the Setup .exe in dist/
npm run dist:win-portable   # build the portable .exe in dist/
```

Project layout:

| Path | Purpose |
| --- | --- |
| `app/index.html` | The complete school application (single offline file) |
| `electron/main.js` | Desktop shell: window, menu, printing, save-as for exports, single instance |
| `build/icon.ico` | Application icon |
| `.github/workflows/githubworkflow.yml` | CI: checks the code, builds the Windows `.exe`, smoke-tests the install, publishes releases |
| `School-Management-System1_0upgrade.html` | Original web file (kept unchanged) |

### Automatic Windows builds (GitHub Actions)

- Every push and pull request builds the `.exe` files. Download them from the run's **Artifacts**.
- To publish a downloadable release for PCs:

```bash
git tag v1.0.1
git push origin v1.0.1
```

The workflow then creates a GitHub Release with the installer and portable `.exe` attached.
