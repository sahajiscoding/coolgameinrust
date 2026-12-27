'use strict';
/*
 * NEON VELOCITY launcher renderer.
 *
 * Runs in two modes:
 *  - Electron (desktop): window.launcherAPI is injected by preload.js and
 *    every action talks to the main process (real updates, real launches).
 *  - Web preview (plain browser): a self-contained mock with demo data and
 *    a simulated download, so the UI can be reviewed anywhere.
 */

const REPO_URL = 'https://github.com/sahajiscoding/coolgameinrust';
const RELEASES_URL = REPO_URL + '/releases';
const IS_ELECTRON = Boolean(window.launcherAPI);

const $ = (sel) => document.querySelector(sel);
const $$ = (sel) => Array.from(document.querySelectorAll(sel));

const MOCK_MANIFEST = {
  version: '1.1.0',
  channel: 'stable',
  changelog: [
    'New: downtown neon signage and a Vice District police station landmark',
    'Improved: traffic now slows for pedestrians at crossings',
    'Fixed: handbrake drift on wet corners felt glued to the road',
    'Visuals: Lumen reflections + virtual shadow maps enabled by default',
  ],
  platformKey: 'windows-x86_64',
  size: 2411724800,
  verified: true,
  downloadAvailable: true,
};

const state = {
  version: '1.0.0',
  installedVersion: null,
  latestVersion: null,
  manifest: null,
  gameInstalled: false,
  gameExe: '',
  installDir: '',
  platformKey: '—',
  manifestUrl: '',
  checking: false,
  downloading: false,
  settings: {
    autoCheck: true,
    autoDownload: false,
    closeOnLaunch: false,
    channel: 'stable',
    installDir: '',
    manifestUrl: '',
  },
};

// ---------------------------------------------------------------- DOM helpers
function log(message) {
  const list = $('#logList');
  const now = new Date();
  const stamp = now.toLocaleTimeString([], { hour12: false });
  const item = document.createElement('li');
  const time = document.createElement('span');
  time.className = 'log-time';
  time.textContent = stamp;
  item.appendChild(time);
  item.appendChild(document.createTextNode(message));
  if (list) {
    list.prepend(item);
    while (list.children.length > 60) list.lastChild.remove();
  }
}

function setStatus(text, tone) {
  $('#statusText').textContent = text;
  $('#sideStatus').textContent = text;
  $('#footerStatus').textContent = text;
  const dotClass = tone === 'busy' ? 'dot busy' : tone === 'error' ? 'dot error' : 'dot';
  $('#statusDot').className = dotClass;
  $('#footerDot').className = dotClass;
  $('#spinner').hidden = !(state.checking || state.downloading);
}

function toast(message, type) {
  const wrap = $('#toasts');
  const el = document.createElement('div');
  el.className = 'toast' + (type ? ' ' + type : '');
  el.textContent = message;
  wrap.appendChild(el);
  setTimeout(() => {
    el.classList.add('out');
    setTimeout(() => el.remove(), 320);
  }, 4200);
}

function setProgress(percent, label) {
  const show = percent !== null && percent >= 0;
  $$('.progress-wrap').forEach((w) => { w.hidden = !show; });
  if (!show) return;
  $$('.progress-fill').forEach((f) => { f.style.width = percent + '%'; });
  $$('.progress-pct').forEach((p) => { p.textContent = percent + '%'; });
  if (label) $$('.progress-label').forEach((l) => { l.textContent = label; });
}

function formatBytes(bytes) {
  if (!bytes) return '—';
  const units = ['B', 'KB', 'MB', 'GB'];
  let value = bytes;
  let unit = 0;
  while (value >= 1024 && unit < units.length - 1) {
    value /= 1024;
    unit += 1;
  }
  return `${value.toFixed(unit === 0 ? 0 : 1)} ${units[unit]}`;
}

function showPage(name) {
  $$('.nav-btn').forEach((b) => b.classList.toggle('active', b.dataset.page === name));
  $$('.page').forEach((p) => { p.hidden = p.id !== 'page-' + name; });
}

function renderChangelog(items) {
  const renderInto = (selector) => {
    const list = $(selector);
    if (!list) return;
    list.innerHTML = '';
    if (!items || items.length === 0) {
      const li = document.createElement('li');
      li.className = 'muted';
      li.textContent = 'No changelog available.';
      list.appendChild(li);
      return;
    }
    items.slice(0, 8).forEach((entry) => {
      const li = document.createElement('li');
      li.textContent = entry;
      list.appendChild(li);
    });
  };
  renderInto('#playChangelog');
  renderInto('#updChangelog');
}

function updateAvailable() {
  return !state.gameInstalled || (state.latestVersion !== null && state.installedVersion !== state.latestVersion);
}

function renderState() {
  const installed = state.installedVersion;
  const latest = state.latestVersion;

  $('#launcherVersion').textContent = 'v' + state.version;
  $('#heroVersionPill').textContent = installed ? 'v' + installed : 'NOT INSTALLED';
  $('#sideInstalledVersion').textContent = installed ? 'v' + installed : '—';
  $('#sideLatestVersion').textContent = latest ? 'v' + latest : '—';
  $('#sidePlatform').textContent = state.platformKey || '—';
  $('#sideInstallPath').textContent = state.gameInstalled ? (state.installDir || state.gameExe) : 'Not installed yet';
  $('#sideInstallPath').title = state.installDir || '';

  // cards
  $('#cardInstalled').textContent = installed ? 'v' + installed : '—';
  $('#cardInstalledSub').textContent = state.gameInstalled ? 'Ready to play' : 'Game not installed';
  $('#cardLatest').textContent = latest ? 'v' + latest : '—';
  $('#cardLatestSub').textContent = latest
    ? (installed === latest ? 'Up to date' : 'Update available')
    : 'Press “Check for updates”';
  $('#cardPath').textContent = state.installDir || '—';
  $('#cardPath').title = state.installDir || '';

  // updates page versions
  $('#updCurrent').textContent = installed ? 'v' + installed : '—';
  $('#updLatest').textContent = latest ? 'v' + latest : '—';
  $('#updLatestSub').textContent = latest
    ? (installed === latest ? 'You are up to date' : `Update available • ${formatBytes(state.manifest && state.manifest.size)}`)
    : 'not checked yet';

  // buttons
  const playBtn = $('#playBtn');
  playBtn.disabled = state.downloading || state.checking;
  playBtn.textContent = state.gameInstalled ? 'Play' : 'Download game';

  const hasUpdate = state.gameInstalled && latest && installed !== latest;
  const updateBtn = $('#updateBtn');
  updateBtn.hidden = !hasUpdate || state.downloading;
  if (hasUpdate) updateBtn.textContent = `Update to v${latest}`;

  const downloadBtn = $('#downloadBtn');
  downloadBtn.hidden = !updateAvailable() || state.latestVersion === null || state.downloading;
  downloadBtn.textContent = state.gameInstalled ? 'Download update' : 'Download game';

  $('#updateBadge').hidden = !hasUpdate;

  $('#checkBtn').disabled = state.checking || state.downloading;
  $('#checkBtn2').disabled = state.checking || state.downloading;

  // technical details
  $('#techManifest').textContent = state.manifestUrl || '—';
  $('#techPlatform').textContent = state.platformKey || '—';
  $('#techExe').textContent = state.gameExe || '—';
  $('#techChecksum').textContent = state.manifest
    ? (state.manifest.verified ? 'SHA-256 verified ✓' : 'not published for this build')
    : '—';

  // settings controls (only write when not focused to avoid clobbering typing)
  const setIfIdle = (selector, apply) => {
    const el = $(selector);
    if (el && document.activeElement !== el) apply(el);
  };
  setIfIdle('#installDirInput', (el) => { el.value = state.settings.installDir || ''; });
  setIfIdle('#manifestUrlInput', (el) => { el.value = state.settings.manifestUrl || ''; });
  ['autoCheck', 'autoDownload', 'closeOnLaunch'].forEach((key) => {
    const map = { autoCheck: '#autoCheckToggle', autoDownload: '#autoDownloadToggle', closeOnLaunch: '#closeOnLaunchToggle' };
    const el = $(map[key]);
    if (el) el.checked = Boolean(state.settings[key]);
    const el2 = $(map[key] + '2');
    if (el2) el2.checked = Boolean(state.settings[key]);
  });
  $$('#channelSegmented button').forEach((b) => {
    b.classList.toggle('active', b.dataset.channel === state.settings.channel);
  });
  setStatus(
    state.downloading ? 'Downloading update...' :
    state.checking ? 'Checking for updates...' :
    hasUpdate ? `Update available: v${latest}` :
    state.gameInstalled ? 'Ready' : 'Game not installed',
    state.checking || state.downloading ? 'busy' : 'ok'
  );
}

// ------------------------------------------------------------------ actions
async function checkUpdates(fromAuto) {
  if (state.checking || state.downloading) return;
  state.checking = true;
  renderState();
  log('Checking for updates' + (fromAuto ? ' (automatic)' : '') + '...');

  try {
    let result;
    if (IS_ELECTRON) {
      result = await window.launcherAPI.checkUpdates();
    } else {
      await new Promise((r) => setTimeout(r, 900));
      result = {
        manifest: { ...MOCK_MANIFEST },
        currentVersion: state.installedVersion || state.version,
        updateAvailable: true,
        gameInstalled: state.gameInstalled,
      };
    }
    state.manifest = result.manifest;
    state.latestVersion = result.manifest.version;
    state.gameInstalled = Boolean(result.gameInstalled) || state.gameInstalled;
    renderChangelog(result.manifest.changelog);
    const hasNewer = state.gameInstalled && state.installedVersion !== state.latestVersion;
    log(
      hasNewer
        ? `Update available: v${state.latestVersion} (${formatBytes(result.manifest.size)})`
        : state.gameInstalled
          ? `Up to date (v${state.latestVersion})`
          : `Game not installed - v${state.latestVersion} is ready to download`
    );
    $('#updStatusText').textContent =
      (hasNewer ? `v${state.latestVersion} is available.` : 'You are up to date.') +
      (result.manifest.fallbackUsed ? ' (served via Apple Silicon build)' : '');
    if (hasNewer && state.settings.autoDownload) {
      log('Auto-download is on - starting download.');
      state.checking = false;
      downloadUpdate(false);
      return;
    }
    if (hasNewer) toast(`Update available: v${state.latestVersion}`, 'success');
  } catch (err) {
    log('Update check failed: ' + err.message);
    setStatus('Offline / update check failed', 'error');
    toast('Could not check for updates (you can still play): ' + err.message, 'error');
    $('#updStatusText').textContent = 'Check failed: ' + err.message;
  } finally {
    state.checking = false;
    renderState();
  }
}

function downloadUpdate(force) {
  if (state.downloading || state.checking) return Promise.resolve();
  state.downloading = true;
  renderState();
  setProgress(0, 'Preparing download...');
  log('Downloading update...');

  if (IS_ELECTRON) {
    return window.launcherAPI.downloadUpdate(Boolean(force)).then((res) => {
      state.downloading = false;
      setProgress(null);
      if (!res.ok) {
        log('Download failed: ' + res.error);
        setStatus('Download failed', 'error');
        toast('Download failed: ' + res.error, 'error');
        renderState();
        return;
      }
      if (res.result && res.result.status === 'uptodate') {
        log('Already up to date.');
        setStatus('Up to date');
      } else {
        state.installedVersion = res.result.version;
        state.latestVersion = res.result.version;
        state.gameInstalled = true;
        log(`Installed game v${res.result.version}${res.result.verified ? ' (checksum verified)' : ''}`);
        setStatus('Update installed');
        toast(`Neon Velocity v${res.result.version} installed. Hit PLAY!`, 'success');
      }
      if (res.state) applyDesktopState(res.state);
      renderState();
    }).catch((err) => {
      state.downloading = false;
      setProgress(null);
      log('Download failed: ' + err.message);
      setStatus('Download failed', 'error');
      toast('Download failed: ' + err.message, 'error');
      renderState();
    });
  }

  // Web-preview simulation
  return new Promise((resolve) => {
    let pct = 0;
    const timer = setInterval(() => {
      pct += Math.random() * 9 + 3;
      if (pct >= 100) {
        pct = 100;
        clearInterval(timer);
        state.downloading = false;
        state.installedVersion = MOCK_MANIFEST.version;
        state.latestVersion = MOCK_MANIFEST.version;
        state.gameInstalled = true;
        state.gameExe = '~/Games/NeonVelocity/Binaries/Win64/NeonVelocity.exe';
        setProgress(100, 'Installed');
        log(`Installed game v${MOCK_MANIFEST.version} (simulated, checksum verified)`);
        setStatus('Update installed (simulation)');
        toast('Simulation complete - in the desktop launcher this installs the real UE build.', 'success');
        renderState();
        setTimeout(() => setProgress(null), 900);
        resolve();
        return;
      }
      setProgress(Math.floor(pct), `Downloading v${MOCK_MANIFEST.version}... ${formatBytes((MOCK_MANIFEST.size * pct) / 100)} / ${formatBytes(MOCK_MANIFEST.size)}`);
    }, 220);
  });
}

async function launchGame() {
  if (!state.gameInstalled) {
    log('Game not installed - downloading first.');
    await checkUpdates(false);
    await downloadUpdate(true);
    return;
  }
  if (!IS_ELECTRON) {
    toast('Web preview only - open the desktop launcher (npm start in launcher/) to play the real Unreal build.', 'error');
    log('Launch requested in web preview (no desktop binary available).');
    return;
  }
  log('Launching game...');
  const result = await window.launcherAPI.launchGame();
  if (result.ok) {
    toast('Game launched. Have fun in Vice District!');
    log('Launched: ' + result.exePath);
  } else {
    log('Launch failed: ' + result.error);
    toast('Launch failed: ' + result.error, 'error');
  }
}

async function saveSettings(partial, quiet) {
  state.settings = { ...state.settings, ...partial };
  if (IS_ELECTRON) {
    try {
      const fresh = await window.launcherAPI.saveSettings(state.settings);
      applyDesktopState(fresh);
    } catch (err) {
      log('Could not save settings: ' + err.message);
    }
  }
  if (!quiet) log('Settings saved.');
  renderState();
}

function applyDesktopState(desktop) {
  state.version = desktop.version || state.version;
  state.installedVersion = desktop.installedVersion || null;
  state.gameInstalled = Boolean(desktop.gameInstalled);
  state.gameExe = desktop.exePath || '';
  state.installDir = desktop.installDir || '';
  state.platformKey = desktop.platformKey || state.platformKey;
  state.manifestUrl = desktop.manifestUrl || '';
  if (desktop.settings) state.settings = { ...state.settings, ...desktop.settings };
}

// --------------------------------------------------------------------- init
async function init() {
  $('#modeLabel').textContent = IS_ELECTRON ? 'desktop' : 'web preview';

  if (IS_ELECTRON) {
    window.launcherAPI.onProgress(({ percent, label }) => {
      setProgress(percent, label || 'Downloading...');
    });
    window.launcherAPI.onLauncherUpdate((data) => {
      const banner = $('#launcherUpdateBanner');
      const text = $('#launcherUpdateText');
      const restartBtn = $('#launcherRestartBtn');
      const downloadBtn = $('#launcherUpdateDownloadBtn');
      if (data.type === 'available') {
        banner.hidden = false;
        restartBtn.hidden = true;
        downloadBtn.hidden = false;
        text.textContent = `Launcher v${data.version} is available.`;
        log(`Launcher update available: v${data.version}`);
      } else if (data.type === 'progress') {
        text.textContent = `Downloading launcher update... ${data.percent}%`;
      } else if (data.type === 'downloaded') {
        banner.hidden = false;
        downloadBtn.hidden = true;
        restartBtn.hidden = false;
        text.textContent = `Launcher v${data.version} downloaded - restart to finish installing.`;
        log('Launcher update downloaded.');
      } else if (data.type === 'error') {
        toast('Launcher update error: ' + data.message, 'error');
      }
    });
    try {
      const desktop = await window.launcherAPI.getState();
      applyDesktopState(desktop);
      log('Launcher ready (desktop).');
    } catch (err) {
      log('Could not load launcher state: ' + err.message);
    }
  } else {
    state.installedVersion = '1.0.0';
    state.gameInstalled = true;
    state.installDir = '~/Games/NeonVelocity';
    state.gameExe = '~/Games/NeonVelocity/Binaries/Win64/NeonVelocity.exe';
    state.platformKey = 'windows-x86_64';
    state.manifestUrl = 'https://raw.githubusercontent.com/sahajiscoding/coolgameinrust/main/updates/latest.json';
    renderChangelog(MOCK_MANIFEST.changelog);
    log('Web preview mode - demo data. The desktop Electron launcher performs real updates.');
  }

  renderState();

  if (state.settings.autoCheck) {
    checkUpdates(true);
  }
}

// ------------------------------------------------------------------- events
$$('.nav-btn').forEach((btn) => {
  btn.addEventListener('click', () => showPage(btn.dataset.page));
});

$('#playBtn').addEventListener('click', launchGame);
$('#updateBtn').addEventListener('click', () => downloadUpdate(false));
$('#downloadBtn').addEventListener('click', () => downloadUpdate(false));
$('#checkBtn').addEventListener('click', () => checkUpdates(false));
$('#checkBtn2').addEventListener('click', () => checkUpdates(false));

const openFolder = async () => {
  if (!IS_ELECTRON) {
    toast('Install folder: ' + (state.installDir || '—'));
    return;
  }
  const res = await window.launcherAPI.openFolder();
  if (!res.ok) toast('Could not open folder: ' + res.error, 'error');
};
$('#openFolderBtn').addEventListener('click', openFolder);
$('#openFolderBtn2').addEventListener('click', openFolder);

$('#browseBtn').addEventListener('click', async () => {
  if (!IS_ELECTRON) {
    toast('Folder picker is available in the desktop launcher.');
    return;
  }
  const picked = await window.launcherAPI.selectInstallDir();
  if (picked) {
    await saveSettings({ installDir: picked });
    const fresh = await window.launcherAPI.getState();
    applyDesktopState(fresh);
    renderState();
    log('Install folder set to ' + picked);
  }
});

$('#resetManifestBtn').addEventListener('click', async () => {
  $('#manifestUrlInput').value = '';
  await saveSettings({ manifestUrl: '' });
});

$('#resetSettingsBtn').addEventListener('click', async () => {
  await saveSettings({
    autoCheck: true,
    autoDownload: false,
    closeOnLaunch: false,
    channel: 'stable',
    installDir: '',
    manifestUrl: '',
  });
  toast('Settings reset to defaults.', 'success');
});

$$('#channelSegmented button').forEach((btn) => {
  btn.addEventListener('click', async () => {
    await saveSettings({ channel: btn.dataset.channel });
    log('Update channel: ' + btn.dataset.channel);
    checkUpdates(false);
  });
});

const bindToggle = (selector, key) => {
  const el = $(selector);
  if (el) el.addEventListener('change', () => saveSettings({ [key]: el.checked }, true));
};
bindToggle('#autoCheckToggle', 'autoCheck');
bindToggle('#autoCheckToggle2', 'autoCheck');
bindToggle('#autoDownloadToggle', 'autoDownload');
bindToggle('#autoDownloadToggle2', 'autoDownload');
bindToggle('#closeOnLaunchToggle', 'closeOnLaunch');
bindToggle('#closeOnLaunchToggle2', 'closeOnLaunch');

const bindText = (selector, key) => {
  const el = $(selector);
  if (!el) return;
  el.addEventListener('change', async () => {
    await saveSettings({ [key]: el.value.trim() });
    if (IS_ELECTRON) {
      const fresh = await window.launcherAPI.getState();
      applyDesktopState(fresh);
      renderState();
    }
  });
};
bindText('#installDirInput', 'installDir');
bindText('#manifestUrlInput', 'manifestUrl');

$$('[data-exturl]').forEach((btn) => {
  btn.addEventListener('click', async () => {
    const url = btn.dataset.exturl;
    if (IS_ELECTRON) {
      await window.launcherAPI.openExternal(url);
    } else {
      window.open(url, '_blank', 'noopener');
    }
  });
});

$('#launcherUpdateDownloadBtn').addEventListener('click', async () => {
  if (!IS_ELECTRON) return;
  $('#launcherUpdateText').textContent = 'Downloading launcher update...';
  const res = await window.launcherAPI.downloadLauncherUpdate();
  if (!res.ok) toast('Launcher download failed: ' + res.error, 'error');
});
$('#launcherRestartBtn').addEventListener('click', async () => {
  if (!IS_ELECTRON) return;
  await window.launcherAPI.quitAndInstall();
});

init();
