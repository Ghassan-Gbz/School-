# 🏫 School Management System — Windows App

Complete school management software for Windows: admissions, fees, attendance,
examinations & results, ID cards, staff, salary, expenses, reports and printing —
all in one easy app (English + اردو help inside).

## ⬇️ Download & install (ready-made setup)

**[`School-Management-System-Setup-1.0.0.exe`](./School-Management-System-Setup-1.0.0.exe)** — repo root (≈378 KB)

1. Copy the setup file to the school PC (Windows 10/11).
2. Double-click it → **Next → Install → Finish** (no admin rights needed).
3. Open **School Management System** from the Desktop shortcut.
4. First login: username **`admin`**, password **`admin`**
   → immediately change it in **Settings → Security**, and create a Recovery Code.
5. In **Settings**, enter your school name, address, logo and class-wise fees.

> The app needs Google Chrome or Microsoft Edge (pre-installed on almost every
> Windows PC) to display its window. Everything else — data, photos, printing —
> is stored inside the app itself, fully offline.

See [BUILD_EXE.md](./BUILD_EXE.md) to rebuild the setup file yourself
(ready NSIS installer + a standalone Electron build via local `npm run build:win`
or the one-click GitHub Actions workflow).

## ✨ Features (everything in the app)

- **Dashboard & analytics** — totals, charts, today's collection, quick search (name / father / admission no. / mobile)
- **Admissions** — normal & bulk admission (CSV import/template), printable admission forms, admission-fee records, advance payments & allocation
- **Students** — profiles & photos (camera capture), edit/promote/transfer/left, class-wise strength, parent contact directory with WhatsApp buttons
- **Fees (Accountant desk)** — class-wise monthly fee, monthly fee generation, vouchers, receipts, partial/advance payments, discounts, fee defaulters, class-wise collection & fee status, exam-fee management, fee cards
- **Attendance** — students manual + **barcode/camera scan**, monthly reports; staff attendance & reports
- **Examinations** — create exams, marks entry, result cards/DMC, position holders, grade certificates, promotions & history
- **ID cards & barcodes** — individual/class-wise printing, barcode management
- **Staff** — teacher profiles, salary generation & payment slips
- **Principal & Accountant desk** — all income vs expenses, teacher payments (with void+reason audit)
- **Expenses**, **Books** (inventory, issue, reports), **Timetable** builder, **Subjects**, **Classes & Sections**
- **Reports** — students, defaulters, unpaid fee, discounts, class summary, income, expenses, salary, admissions, attendance… print / PDF / CSV export
- **Smart alerts** — fee due dates, birthdays, low stock of pending tasks, backup reminders (configurable in Settings)
- **Backup & restore** — one-click JSON backup, restore, auto-backup to a connected folder
- **Security** — login password, recovery code, separate Fee PIN for collection, admin-password checks for edits/deletes
- **Settings** — school info & logo, signatures for receipts, ID-card/voucher design, themes, sounds, Urdu/English help guide

## 💾 Where is my school data?

| Setup | Data location |
|---|---|
| Ready setup (NSIS) | `%LOCALAPPDATA%\SchoolManagementSystem\BrowserProfile` |
| Electron build | `%APPDATA%\School Management System` |

Uninstalling/reinstalling **does not delete** the data folder — your records
survive reinstalls and updates. Still, use **Settings → Backup Now** regularly
and keep the JSON file safe (USB/cloud). To move to a new PC: install → login →
**Settings → Restore** → choose the backup file. Moving between the two setups
also works the same way (backup → restore).

## 🖨️ Printing

Receipts, vouchers, ID cards, fee cards, result cards, certificates, admission
forms and reports all print through the normal Windows print dialog
(Print / Save as PDF).

## 📁 Repo layout

- `School-Management-System1_0upgrade.html` — the original single-file app (source of truth)
- `app/index.html` — identical copy packaged into the installers
- `School-Management-System-Setup-1.0.0.exe` — ready-to-install Windows setup
- `installer/` — NSIS installer script, payload & Linux rebuild script
- `launcher/` — small Windows launcher source (icon + version info included)
- `main.js` + `package.json` — Electron desktop build (Option B, see BUILD_EXE.md)
- `.github/workflows/build-windows-exe.yml` — one-click GitHub build of the Electron setup EXE
