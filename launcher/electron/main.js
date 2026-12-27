'use strict';
/**
 * NEON VELOCITY launcher — Electron main process.
 *
 * Responsibilities: window, settings persistence, update orchestration
 * (via ./updater + electron-updater for the launcher itself), game
 * launching, and a narrow IPC surface for the sandboxed renderer.
 */
const { app, BrowserWindow, ipcMain, shell, dialog } = require('electron');
const { spawn } = require('child_process');
const fs = require('fs');
const path = require('path');

const updater = require('./updater');

let extractZip = null;
try {
  extractZip = require('extract-zip');
} catch (_) {
  extractZip = null;
}

let mainWindow = null;
let autoUpdater = null;

const DEFAULT_SETTINGS = {
  autoCheck: true,
  autoDownload: false,
  closeOnLaunch: false,
  channel: 'stable',
  installDir: '',
  manifestUrl: '',
};
let settings = { ...DEFAULT_SETTINGS };

function settingsPath() {
  return path.join(app.getPath('userData'), 'settings.json');
}

function loadSettings() {
  try {
    const raw = JSON.parse(fs.readFileSync(settingsPath(), 'utf8'));
    settings = { ...DEFAULT_SETTINGS, ...(raw || {}) };
  } catch (_) {
    settings = { ...DEFAULT_SETTINGS };
  }
}

function saveSettings() {
  try {
    fs.mkdirSync(path.dirname(settingsPath()), { recursive: true });
    fs.writeFileSync(settingsPath(), JSON.stringify(settings, null, 2) + '\n');
  } catch (_) { /* non-fatal */ }
}

function getInstallDir() {
  if (settings.installDir && String(settings.installDir).trim()) {
    return String(settings.installDir).trim();
  }
  if (app.isPackaged) {
    return path.join(path.dirname(process.execPath), 'NeonVelocityGame');
  }
  return path.join(app.getPath('home'), 'NeonVelocityGame');
}

function getManifestUrl() {
  if (settings.manifestUrl && String(settings.manifestUrl).trim()) {
    return String(settings.manifestUrl).trim();
  }
  if (settings.channel === 'beta') {
    return updater.DEFAULT_MANIFEST_URL.replace('latest.json', 'beta.json');
  }
  return updater.DEFAULT_MANIFEST_URL;
}

function resolveGame() {
  const installDir = getInstallDir();
  const exePath = updater.findGameExecutable(installDir);
  const installedVersion = updater.readInstalledVersion(installDir);
  return {
    installDir,
    exePath,
    gameInstalled: Boolean(exePath),
    installedVersion: installedVersion || (exePath ? app.getVersion() : null),
  };
}

function getState() {
  const game = resolveGame();
  return {
    version: app.getVersion(),
    platformKey: updater.platformKey(),
    manifestUrl: getManifestUrl(),
    settings: { ...settings },
    ...game,
  };
}

function sendToRenderer(channel, payload) {
  if (mainWindow && !mainWindow.isDestroyed()) {
    mainWindow.webContents.send(channel, payload);
  }
}

function createWindow() {
  mainWindow = new BrowserWindow({
    width: 1240,
    height: 800,
    minWidth: 1020,
    minHeight: 660,
    title: 'NEON VELOCITY — Launcher',
    backgroundColor: '#070812',
    autoHideMenuBar: true,
    icon: path.join(__dirname, '..', 'build', 'icon.png'),
    webPreferences: {
      preload: path.join(__dirname, 'preload.js'),
      contextIsolation: true,
      nodeIntegration: false,
      sandbox: true,
    },
  });

  mainWindow.loadFile(path.join(__dirname, '..', 'renderer', 'index.html'));
  mainWindow.webContents.setWindowOpenHandler(({ url }) => {
    if (url.startsWith('https://github.com/')) shell.openExternal(url);
    return { action: 'deny' };
  });
  mainWindow.on('closed', () => {
    mainWindow = null;
  });
}

function setupLauncherSelfUpdate() {
  if (!app.isPackaged) return;
  try {
    ({ autoUpdater } = require('electron-updater'));
  } catch (_) {
    autoUpdater = null;
    return;
  }
  autoUpdater.autoDownload = false;
  autoUpdater.on('update-available', (info) => {
    sendToRenderer('launcher:launcher-update', { type: 'available', version: info.version });
  });
  autoUpdater.on('download-progress', (p) => {
    sendToRenderer('launcher:launcher-update', {
      type: 'progress',
      percent: Math.round(p.percent || 0),
    });
  });
  autoUpdater.on('update-downloaded', (info) => {
    sendToRenderer('launcher:launcher-update', { type: 'downloaded', version: info.version });
  });
  autoUpdater.on('error', (err) => {
    sendToRenderer('launcher:launcher-update', { type: 'error', message: String(err && err.message || err) });
  });
  autoUpdater.checkForUpdates().catch(() => {});
}

app.whenReady().then(() => {
  loadSettings();
  createWindow();
  setupLauncherSelfUpdate();

  app.on('activate', () => {
    if (BrowserWindow.getAllWindows().length === 0) createWindow();
  });
});

app.on('window-all-closed', () => {
  if (process.platform !== 'darwin') app.quit();
});

// ---------------------------------------------------------------- IPC API
ipcMain.handle('launcher:get-state', () => getState());

ipcMain.handle('launcher:save-settings', (_event, partial) => {
  settings = { ...settings, ...(partial || {}) };
  saveSettings();
  return getState();
});

ipcMain.handle('launcher:check-updates', async () => {
  const manifest = await updater.fetchManifest(getManifestUrl());
  const resolved = updater.resolvePlatform(manifest, updater.platformKey());
  const game = resolveGame();
  const currentVersion = game.installedVersion || app.getVersion();
  const hasNewer = updater.isNewer(manifest.version, currentVersion);
  return {
    manifest: {
      version: manifest.version,
      channel: manifest.channel,
      changelog: manifest.changelog,
      platformKey: resolved.key,
      fallbackUsed: resolved.fallbackUsed,
      size: resolved.entry ? resolved.entry.size : 0,
      verified: Boolean(resolved.entry && resolved.entry.sha256),
      downloadAvailable: Boolean(resolved.entry),
    },
    currentVersion,
    updateAvailable: hasNewer || !game.gameInstalled,
    hasNewer,
    gameInstalled: game.gameInstalled,
  };
});

ipcMain.handle('launcher:download-update', async (event, force) => {
  if (!extractZip) {
    return { ok: false, error: 'extract-zip is not installed (run: npm install in launcher/)' };
  }
  let lastPercent = -1;
  const game = resolveGame();
  try {
    const result = await updater.downloadAndInstallUpdate({
      manifestUrl: getManifestUrl(),
      installDir: game.installDir,
      currentVersion: game.installedVersion || app.getVersion(),
      extractor: extractZip,
      force: Boolean(force) || !game.gameInstalled,
      onProgress: (fraction, label) => {
        const percent = Math.round(fraction * 100);
        if (percent !== lastPercent) {
          lastPercent = percent;
          event.sender.send('launcher:update-progress', { percent, label });
        }
      },
    });
    return { ok: true, result, state: getState() };
  } catch (err) {
    return { ok: false, error: err.message || String(err) };
  }
});

ipcMain.handle('launcher:launch-game', () => {
  const game = resolveGame();
  if (!game.exePath || !fs.existsSync(game.exePath)) {
    return { ok: false, error: 'Game executable not found. Click DOWNLOAD to install it first.' };
  }
  try {
    const child = spawn(game.exePath, [], {
      cwd: path.dirname(game.exePath),
      detached: true,
      stdio: 'ignore',
    });
    child.unref();
    if (settings.closeOnLaunch && mainWindow) {
      mainWindow.close();
    }
    return { ok: true, exePath: game.exePath };
  } catch (err) {
    return { ok: false, error: err.message || String(err) };
  }
});

ipcMain.handle('launcher:open-folder', async () => {
  const installDir = getInstallDir();
  try { fs.mkdirSync(installDir, { recursive: true }); } catch (_) { /* ignore */ }
  const err = await shell.openPath(installDir);
  return err ? { ok: false, error: err } : { ok: true };
});

ipcMain.handle('launcher:open-external', (_event, url) => {
  if (typeof url === 'string' && url.startsWith('https://github.com/sahajiscoding/coolgameinrust')) {
    shell.openExternal(url);
    return { ok: true };
  }
  return { ok: false, error: 'Blocked external URL' };
});

ipcMain.handle('launcher:select-install-dir', async () => {
  const result = await dialog.showOpenDialog(mainWindow, {
    title: 'Choose game install folder',
    properties: ['openDirectory', 'createDirectory'],
  });
  return !result.canceled && result.filePaths.length ? result.filePaths[0] : null;
});

ipcMain.handle('launcher:download-launcher-update', async () => {
  if (!autoUpdater) return { ok: false, error: 'Launcher self-update is only available in the packaged app.' };
  try {
    await autoUpdater.downloadUpdate();
    return { ok: true };
  } catch (err) {
    return { ok: false, error: err.message || String(err) };
  }
});

ipcMain.handle('launcher:quit-and-install', () => {
  if (autoUpdater) autoUpdater.quitAndInstall();
  return { ok: true };
});
