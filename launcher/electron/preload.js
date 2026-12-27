'use strict';
const { contextBridge, ipcRenderer } = require('electron');

contextBridge.exposeInMainWorld('launcherAPI', {
  getState: () => ipcRenderer.invoke('launcher:get-state'),
  saveSettings: (settings) => ipcRenderer.invoke('launcher:save-settings', settings),
  checkUpdates: () => ipcRenderer.invoke('launcher:check-updates'),
  downloadUpdate: (force) => ipcRenderer.invoke('launcher:download-update', force),
  launchGame: () => ipcRenderer.invoke('launcher:launch-game'),
  openFolder: () => ipcRenderer.invoke('launcher:open-folder'),
  openExternal: (url) => ipcRenderer.invoke('launcher:open-external', url),
  selectInstallDir: () => ipcRenderer.invoke('launcher:select-install-dir'),
  downloadLauncherUpdate: () => ipcRenderer.invoke('launcher:download-launcher-update'),
  quitAndInstall: () => ipcRenderer.invoke('launcher:quit-and-install'),
  onProgress: (callback) => {
    const handler = (_event, data) => callback(data);
    ipcRenderer.on('launcher:update-progress', handler);
    return () => ipcRenderer.removeListener('launcher:update-progress', handler);
  },
  onLauncherUpdate: (callback) => {
    const handler = (_event, data) => callback(data);
    ipcRenderer.on('launcher:launcher-update', handler);
    return () => ipcRenderer.removeListener('launcher:launcher-update', handler);
  },
});
