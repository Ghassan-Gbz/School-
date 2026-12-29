// School Management System — Electron main process (Windows desktop wrapper)
// Loads the original single-file web app (app/index.html) over a secure
// custom protocol (app://) so that localStorage + IndexedDB data keeps a
// stable origin and survives reinstalls / updates.
// All app features (camera, printing, downloads, backups, WhatsApp links)
// are preserved by the handlers below.
const { app, BrowserWindow, dialog, protocol, net, shell, Menu, session } = require('electron');
const path = require('path');
const { pathToFileURL } = require('url');

const APP_NAME = 'School Management System';

// Stable user-data folder: %APPDATA%\School Management System
// (Changing installation folder never moves school data.)
app.setName(APP_NAME);

// --- Secure custom protocol: app:// ---------------------------------------
// Must be registered as privileged before the app is ready.
protocol.registerSchemesAsPrivileged([
  { scheme: 'app', privileges: { standard: true, secure: true, supportFetchAPI: true } }
]);

let mainWindow = null;

function registerProtocol() {
  protocol.handle('app', async (request) => {
    try {
      const url = new URL(request.url);
      // The whole app is one file; any path resolves to it.
      const filePath = path.join(__dirname, 'app', 'index.html');
      const response = await net.fetch(pathToFileURL(filePath).toString());
      // net.fetch of a file: URL returns a 200 response with the file body.
      return new Response(response.body, {
        status: 200,
        headers: { 'Content-Type': 'text/html; charset=utf-8' }
      });
    } catch (e) {
      return new Response('Not found', { status: 404 });
    }
  });
}

function createWindow() {
  mainWindow = new BrowserWindow({
    width: 1440,
    height: 900,
    minWidth: 1024,
    minHeight: 600,
    show: false,
    backgroundColor: '#eef3fa',
    title: APP_NAME,
    autoHideMenuBar: true,
    icon: path.join(__dirname, 'build', 'icon.png'),
    webPreferences: {
      nodeIntegration: false,
      contextIsolation: true,
      sandbox: true,
      spellcheck: false
    }
  });

  mainWindow.loadURL('app://index.html');

  mainWindow.once('ready-to-show', () => mainWindow.show());

  // External links (e.g. WhatsApp wa.me buttons) open in the default browser.
  mainWindow.webContents.setWindowOpenHandler(({ url }) => {
    if (/^https?:\/\//i.test(url)) shell.openExternal(url);
    return { action: 'deny' };
  });
  mainWindow.webContents.on('will-navigate', (event, url) => {
    if (!url.startsWith('app://')) {
      event.preventDefault();
      if (/^https?:\/\//i.test(url)) shell.openExternal(url);
    }
  });

  mainWindow.on('closed', () => { mainWindow = null; });
}

function setupPermissionsAndDownloads() {
  const ses = session.defaultSession;

  // Camera (admission photo / barcode scan) + microphone: allow for app:// only.
  const allowedPermissions = new Set(['media', 'audioCapture', 'videoCapture', 'displayCapture']);
  ses.setPermissionRequestHandler((webContents, permission, callback, details) => {
    const url = details && details.requestingUrl ? details.requestingUrl : '';
    callback(url.startsWith('app://') && allowedPermissions.has(permission));
  });
  ses.setPermissionCheckHandler((webContents, permission, requestingOrigin) => {
    return (requestingOrigin || '').startsWith('app://') && allowedPermissions.has(permission);
  });

  // Downloads (CSV exports, JSON backups): ask where to save, like a browser.
  ses.on('will-download', (event, item) => {
    item.once('done', () => {});
    const defaultPath = item.getFilename();
    event.preventDefault();
    const win = BrowserWindow.getFocusedWindow() || mainWindow;
    dialog.showSaveDialog(win, {
      title: 'Save file',
      defaultPath
    }).then((result) => {
      if (result.canceled || !result.filePath) {
        item.cancel();
        return;
      }
      item.setSavePath(result.filePath);
      item.start();
    }).catch(() => item.cancel());
  });
}

function buildMenu() {
  const template = [
    {
      label: 'File',
      submenu: [
        { label: 'Print…', accelerator: 'CmdOrCtrl+P', click: () => mainWindow && mainWindow.webContents.print() },
        { type: 'separator' },
        { role: 'quit', label: 'Exit' }
      ]
    },
    {
      label: 'View',
      submenu: [
        { role: 'reload', label: 'Reload' },
        { role: 'togglefullscreen', label: 'Full Screen' },
        { type: 'separator' },
        { role: 'resetZoom', label: 'Actual Size' },
        { role: 'zoomIn', label: 'Zoom In' },
        { role: 'zoomOut', label: 'Zoom Out' }
      ]
    },
    {
      label: 'Help',
      submenu: [
        {
          label: 'About School Management System',
          click: () => dialog.showMessageBox(mainWindow, {
            type: 'info',
            title: 'About',
            message: APP_NAME,
            detail: 'Version 1.0.0\n\nComplete school management: admissions, fees & receipts, attendance (manual + barcode/camera), examinations & results, ID cards & vouchers, teachers & salary, expenses, reports, books, backups and printing.\n\nFirst login: username "admin", password "admin".\nPlease change the password in Settings → Security after first login.'
          })
        }
      ]
    }
  ];
  Menu.setApplicationMenu(Menu.buildFromTemplate(template));
}

// Single-instance: opening the app twice focuses the existing window.
if (!app.requestSingleInstanceLock()) {
  app.quit();
} else {
  app.on('second-instance', () => {
    if (mainWindow) {
      if (mainWindow.isMinimized()) mainWindow.restore();
      mainWindow.focus();
    }
  });

  app.whenReady().then(() => {
    registerProtocol();
    setupPermissionsAndDownloads();
    buildMenu();
    createWindow();

    app.on('activate', () => {
      if (BrowserWindow.getAllWindows().length === 0) createWindow();
    });
  });

  app.on('window-all-closed', () => {
    if (process.platform !== 'darwin') app.quit();
  });
}

// window.print() inside the app is handled natively by Electron (native
// Windows print dialog) — receipts, ID cards, vouchers and reports print
// exactly as in the browser version.
