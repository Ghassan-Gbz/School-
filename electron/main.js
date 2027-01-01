// Desktop shell for the School Management System.
// Loads the offline app (app/index.html) in a native window. All data is kept
// by the app itself in IndexedDB / localStorage inside the user's profile folder,
// so nothing needs an internet connection.
const { app, BrowserWindow, shell, dialog, Menu, session } = require('electron');
const path = require('path');

const APP_FILE = path.join(__dirname, '..', 'app', 'index.html');
let mainWindow = null;

// Only one copy of the app may run at a time (protects the local database).
if (!app.requestSingleInstanceLock()) {
  app.quit();
}

app.on('second-instance', () => {
  if (mainWindow) {
    if (mainWindow.isMinimized()) mainWindow.restore();
    mainWindow.focus();
  }
});

function buildMenu(win) {
  const template = [
    {
      label: 'File',
      submenu: [
        { label: 'Print / PDF', accelerator: 'CmdOrCtrl+P', click: () => win.webContents.print({ silent: false, printBackground: true }) },
        { type: 'separator' },
        { label: 'Reload', accelerator: 'CmdOrCtrl+R', click: () => win.reload() },
        { label: 'Quit', accelerator: 'CmdOrCtrl+Q', role: 'quit' }
      ]
    },
    {
      label: 'Edit',
      submenu: [
        { role: 'undo' }, { role: 'redo' }, { type: 'separator' },
        { role: 'cut' }, { role: 'copy' }, { role: 'paste' }, { role: 'selectAll' }
      ]
    },
    {
      label: 'View',
      submenu: [
        { role: 'resetZoom' }, { role: 'zoomIn' }, { role: 'zoomOut' },
        { type: 'separator' }, { role: 'togglefullscreen' },
        { type: 'separator' }, { role: 'toggleDevTools' }
      ]
    },
    {
      label: 'Help',
      submenu: [
        { label: 'About School Management System', click: () => dialog.showMessageBox(win, { type: 'info', title: 'About', message: 'School Management System', detail: 'Version ' + app.getVersion() + '\nOffline desktop edition. Your data is stored on this computer.' }) }
      ]
    }
  ];
  return Menu.buildFromTemplate(template);
}

function createWindow() {
  mainWindow = new BrowserWindow({
    width: 1360,
    height: 860,
    minWidth: 900,
    minHeight: 600,
    title: 'School Management System',
    backgroundColor: '#eef3fa',
    show: false,
    webPreferences: {
      contextIsolation: true,
      nodeIntegration: false,
      sandbox: true,
      spellcheck: false
    }
  });

  mainWindow.setMenu(buildMenu(mainWindow));
  mainWindow.loadFile(APP_FILE);
  mainWindow.once('ready-to-show', () => mainWindow.show());

  // WhatsApp links and any other external link open in the normal browser,
  // never inside the school app window.
  mainWindow.webContents.setWindowOpenHandler(({ url }) => {
    if (/^https?:\/\//i.test(url)) shell.openExternal(url);
    return { action: 'deny' };
  });
  mainWindow.webContents.on('will-navigate', (event, url) => {
    if (url !== mainWindow.webContents.getURL()) {
      event.preventDefault();
      if (/^https?:\/\//i.test(url)) shell.openExternal(url);
    }
  });

  mainWindow.on('closed', () => { mainWindow = null; });
}

// Downloads (Excel/CSV exports, backup JSON, receipts) ask where to save.
app.whenReady().then(() => {
  session.defaultSession.on('will-download', (event, item, win) => {
    const target = dialog.showSaveDialogSync(win || mainWindow, {
      defaultPath: item.getFilename(),
      filters: [
        { name: 'Files', extensions: [item.getFilename().split('.').pop() || '*'] },
        { name: 'All files', extensions: ['*'] }
      ]
    });
    if (target) item.setSavePath(target);
    else item.cancel();
  });

  createWindow();

  app.on('activate', () => {
    if (BrowserWindow.getAllWindows().length === 0) createWindow();
  });
});

app.on('window-all-closed', () => {
  if (process.platform !== 'darwin') app.quit();
});
