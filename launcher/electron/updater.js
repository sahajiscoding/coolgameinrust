'use strict';
/**
 * NEON VELOCITY launcher update engine (pure Node, no Electron deps).
 *
 * Flow: fetch updates/latest.json (raw GitHub, with a GitHub Releases API
 * fallback) -> compare versions -> download the platform zip with progress
 * + SHA-256 verification -> extract to a staging dir -> atomically swap it
 * into place (old install kept as a backup until the swap succeeds) ->
 * record the installed version next to the game.
 */
const crypto = require('crypto');
const fs = require('fs');
const http = require('http');
const https = require('https');
const os = require('os');
const path = require('path');

const USER_AGENT = 'NeonVelocityLauncher/1.0.0';
const DEFAULT_MANIFEST_URL =
  'https://raw.githubusercontent.com/sahajiscoding/coolgameinrust/main/updates/latest.json';
const RELEASES_API_URL =
  'https://api.github.com/repos/sahajiscoding/coolgameinrust/releases/latest';
const REPO_URL = 'https://github.com/sahajiscoding/coolgameinrust';

// ------------------------------------------------------------------ versions
function parseVersion(value) {
  if (!value) return null;
  let text = String(value).trim();
  if (text.startsWith('v') || text.startsWith('V')) text = text.slice(1);
  const dash = text.indexOf('-');
  const core = dash >= 0 ? text.slice(0, dash) : text;
  const pre = dash >= 0 ? text.slice(dash + 1) : '';
  const parts = core.split('.').map((p) => {
    const n = parseInt(p, 10);
    return Number.isFinite(n) ? n : 0;
  });
  while (parts.length < 3) parts.push(0);
  if (parts.slice(0, 3).some((n) => !Number.isFinite(n))) return null;
  return { core: parts.slice(0, 3), pre };
}

function compareVersions(a, b) {
  const pa = parseVersion(a);
  const pb = parseVersion(b);
  if (!pa && !pb) return 0;
  if (!pa) return -1;
  if (!pb) return 1;
  for (let i = 0; i < 3; i++) {
    if (pa.core[i] !== pb.core[i]) return pa.core[i] < pb.core[i] ? -1 : 1;
  }
  if (!pa.pre && !pb.pre) return 0;
  if (!pa.pre && pb.pre) return 1; // release > prerelease
  if (pa.pre && !pb.pre) return -1;
  const as = pa.pre.split('.');
  const bs = pb.pre.split('.');
  const len = Math.max(as.length, bs.length);
  for (let i = 0; i < len; i++) {
    if (as[i] === undefined) return -1;
    if (bs[i] === undefined) return 1;
    const an = parseInt(as[i], 10);
    const bn = parseInt(bs[i], 10);
    if (!Number.isNaN(an) && !Number.isNaN(bn) && String(an) === as[i] && String(bn) === bs[i]) {
      if (an !== bn) return an < bn ? -1 : 1;
    } else if (as[i] !== bs[i]) {
      return as[i] < bs[i] ? -1 : 1;
    }
  }
  return 0;
}

function isNewer(remote, local) {
  return compareVersions(remote, local) > 0;
}

// ----------------------------------------------------------------- platform
function platformKeyFor(nodeOs, nodeArch) {
  const osName = { win32: 'windows', darwin: 'macos', linux: 'linux' }[nodeOs] || nodeOs;
  const archName = { x64: 'x86_64', arm64: 'aarch64' }[nodeArch] || nodeArch;
  return `${osName}-${archName}`;
}

function platformKey() {
  return platformKeyFor(process.platform, process.arch);
}

function resolvePlatform(manifest, key) {
  const platforms = (manifest && manifest.platforms) || {};
  if (platforms[key]) return { key, entry: platforms[key], fallbackUsed: false };
  // Apple Silicon builds also run under Rosetta on Intel Macs.
  if (key.startsWith('macos-') && platforms['macos-aarch64']) {
    return { key: 'macos-aarch64', entry: platforms['macos-aarch64'], fallbackUsed: true };
  }
  if (key.startsWith('macos-') && platforms['macos-x86_64']) {
    return { key: 'macos-x86_64', entry: platforms['macos-x86_64'], fallbackUsed: true };
  }
  return { key, entry: null, fallbackUsed: false };
}

function validateManifest(obj) {
  if (!obj || typeof obj !== 'object') throw new Error('Manifest is not an object');
  if (!obj.version || !parseVersion(obj.version)) {
    throw new Error('Manifest has no valid "version" field');
  }
  if (!obj.platforms || typeof obj.platforms !== 'object') {
    throw new Error('Manifest has no "platforms" object');
  }
  const platforms = {};
  for (const [key, entry] of Object.entries(obj.platforms)) {
    if (!entry || typeof entry !== 'object' || !entry.url) continue;
    platforms[key] = {
      url: String(entry.url),
      sha256: entry.sha256 ? String(entry.sha256).toLowerCase() : '',
      size: Number(entry.size) || 0,
    };
  }
  return {
    version: String(obj.version).replace(/^v/i, ''),
    channel: obj.channel ? String(obj.channel) : 'stable',
    changelog: Array.isArray(obj.changelog) ? obj.changelog.map(String) : [],
    platforms,
  };
}

// --------------------------------------------------------------------- http
function fetchJson(url, timeoutMs = 20000, redirectsLeft = 5) {
  return new Promise((resolve, reject) => {
    const lib = url.startsWith('http:') ? http : https;
    const req = lib.get(
      url,
      {
        headers: {
          'User-Agent': USER_AGENT,
          Accept: 'application/vnd.github+json, application/json',
        },
        timeout: timeoutMs,
      },
      (res) => {
        if (res.statusCode >= 300 && res.statusCode < 400 && res.headers.location) {
          res.resume();
          if (redirectsLeft <= 0) return reject(new Error('Too many redirects from ' + url));
          const next = new URL(res.headers.location, url).toString();
          return resolve(fetchJson(next, timeoutMs, redirectsLeft - 1));
        }
        if (res.statusCode !== 200) {
          res.resume();
          return reject(new Error(`HTTP ${res.statusCode} fetching ${url}`));
        }
        const chunks = [];
        res.on('data', (c) => chunks.push(c));
        res.on('end', () => {
          try {
            resolve(JSON.parse(Buffer.concat(chunks).toString('utf8')));
          } catch (err) {
            reject(new Error('Invalid JSON from ' + url + ': ' + err.message));
          }
        });
      }
    );
    req.on('timeout', () => req.destroy(new Error('Request timed out: ' + url)));
    req.on('error', reject);
  });
}

async function fetchManifestFromReleasesApi() {
  const release = await fetchJson(RELEASES_API_URL);
  const assets = Array.isArray(release.assets) ? release.assets : [];
  const manifestAsset = assets.find((a) => a && a.name === 'latest.json' && a.browser_download_url);
  if (manifestAsset) {
    return validateManifest(await fetchJson(manifestAsset.browser_download_url));
  }
  // Construct a manifest from asset naming: NeonVelocity-<platform>.zip
  const platforms = {};
  for (const asset of assets) {
    const match = asset && asset.name && asset.name.match(/^NeonVelocity-(.+)\.zip$/i);
    if (!match || !asset.browser_download_url) continue;
    const digest = asset.digest ? String(asset.digest).replace(/^sha256:/i, '') : '';
    platforms[match[1]] = {
      url: asset.browser_download_url,
      sha256: digest.toLowerCase(),
      size: Number(asset.size) || 0,
    };
  }
  if (Object.keys(platforms).length === 0) {
    throw new Error('Latest GitHub release has no NeonVelocity-<platform>.zip assets');
  }
  return {
    version: String(release.tag_name || '').replace(/^v/i, ''),
    channel: 'stable',
    changelog: release.body
      ? String(release.body).split('\n').map((s) => s.trim()).filter(Boolean)
      : [],
    platforms,
  };
}

async function fetchManifest(manifestUrl) {
  const url = manifestUrl && manifestUrl.trim() ? manifestUrl.trim() : DEFAULT_MANIFEST_URL;
  try {
    return validateManifest(await fetchJson(url));
  } catch (primaryError) {
    try {
      return await fetchManifestFromReleasesApi();
    } catch (fallbackError) {
      throw new Error(
        `Could not fetch update manifest (${primaryError.message}); ` +
          `GitHub Releases fallback also failed (${fallbackError.message})`
      );
    }
  }
}

function downloadFile(url, destPath, options = {}) {
  const { onProgress, expectedSha256, expectedSize, timeoutMs = 60000 } = options;
  return downloadAttempt(url, destPath, onProgress, expectedSha256, expectedSize, timeoutMs, 6)
    .catch((err) => {
      try { if (fs.existsSync(destPath)) fs.unlinkSync(destPath); } catch (_) { /* ignore */ }
      throw err;
    });
}

function downloadAttempt(url, destPath, onProgress, expectedSha256, expectedSize, timeoutMs, redirectsLeft) {
  return new Promise((resolve, reject) => {
    const lib = url.startsWith('http:') ? http : https;
    const req = lib.get(url, { headers: { 'User-Agent': USER_AGENT }, timeout: timeoutMs }, (res) => {
      if (res.statusCode >= 300 && res.statusCode < 400 && res.headers.location) {
        res.resume();
        if (redirectsLeft <= 0) return reject(new Error('Too many redirects downloading update'));
        const next = new URL(res.headers.location, url).toString();
        return resolve(
          downloadAttempt(next, destPath, onProgress, expectedSha256, expectedSize, timeoutMs, redirectsLeft - 1)
        );
      }
      if (res.statusCode !== 200) {
        res.resume();
        return reject(new Error(`HTTP ${res.statusCode} downloading update from ${url}`));
      }
      const total = Number(res.headers['content-length']) || expectedSize || 0;
      let downloaded = 0;
      const hash = crypto.createHash('sha256');
      const file = fs.createWriteStream(destPath);
      file.on('error', reject);
      res.on('data', (chunk) => {
        downloaded += chunk.length;
        hash.update(chunk);
        if (onProgress) {
          onProgress({
            downloaded,
            total,
            fraction: total > 0 ? Math.min(1, downloaded / total) : 0,
          });
        }
      });
      res.pipe(file);
      file.on('finish', () => {
        const sha256 = hash.digest('hex');
        const expected = (expectedSha256 || '').toLowerCase().trim();
        const isPlaceholder = !expected || expected.includes('replace');
        if (!isPlaceholder && expected !== sha256) {
          return reject(
            new Error(
              `Checksum mismatch (expected ${expected.slice(0, 12)}..., got ${sha256.slice(0, 12)}...). ` +
                'The download may be corrupted - please retry.'
            )
          );
        }
        if (expectedSize && downloaded !== expectedSize && total === 0) {
          return reject(new Error(`Size mismatch (expected ${expectedSize} bytes, got ${downloaded})`));
        }
        resolve({ sha256, size: downloaded, verified: !isPlaceholder });
      });
    });
    req.on('timeout', () => req.destroy(new Error('Download timed out')));
    req.on('error', reject);
  });
}

// --------------------------------------------------------------- install fs
function findGameExecutable(rootDir) {
  if (!rootDir || !fs.existsSync(rootDir)) return null;
  const preferredNames =
    process.platform === 'win32'
      ? ['NeonVelocity.exe', 'NeonVelocity']
      : ['NeonVelocity', 'NeonVelocity.exe'];
  const candidates = [];
  const stack = [{ dir: rootDir, depth: 0 }];
  while (stack.length) {
    const { dir, depth } = stack.pop();
    let entries;
    try {
      entries = fs.readdirSync(dir, { withFileTypes: true });
    } catch (_) {
      continue;
    }
    for (const entry of entries) {
      const full = path.join(dir, entry.name);
      if (entry.isDirectory()) {
        if (depth < 6 && !entry.name.startsWith('.') && entry.name !== 'node_modules') {
          stack.push({ dir: full, depth: depth + 1 });
        }
      } else if (entry.isFile() && preferredNames.includes(entry.name)) {
        const inBinaries = full.includes(`${path.sep}Binaries${path.sep}`) ? 0 : 1;
        const inApp = full.includes('.app') ? 0 : 1;
        candidates.push({ full, score: inBinaries * 100 + inApp * 10 + depth + preferredNames.indexOf(entry.name) });
      }
    }
  }
  candidates.sort((a, b) => a.score - b.score);
  return candidates.length ? candidates[0].full : null;
}

function readInstalledVersion(installDir) {
  if (!installDir) return null;
  const jsonCandidates = [
    path.join(installDir, 'version.json'),
    path.join(installDir, 'game.version.json'),
    path.join(installDir, 'NeonVelocity', 'version.json'),
  ];
  for (const candidate of jsonCandidates) {
    try {
      const data = JSON.parse(fs.readFileSync(candidate, 'utf8'));
      if (data && data.version && parseVersion(data.version)) return String(data.version);
    } catch (_) { /* try next */ }
  }
  const textCandidate = path.join(installDir, 'version.txt');
  try {
    const text = fs.readFileSync(textCandidate, 'utf8').trim().split(/\s+/)[0];
    if (text && parseVersion(text)) return text;
  } catch (_) { /* ignore */ }
  return null;
}

function writeInstalledVersion(installDir, version, exeRelPath) {
  const payload = {
    version: String(version),
    exe: exeRelPath || null,
    installedAt: new Date().toISOString(),
  };
  fs.writeFileSync(path.join(installDir, 'version.json'), JSON.stringify(payload, null, 2) + '\n');
}

async function installGameZip(zipPath, installDir, extractZip) {
  if (typeof extractZip !== 'function') {
    throw new Error('No zip extractor available (extract-zip missing)');
  }
  const parentDir = path.dirname(path.resolve(installDir));
  fs.mkdirSync(parentDir, { recursive: true });
  const stagingDir = path.join(
    parentDir,
    `.neon-staging-${path.basename(path.resolve(installDir))}-${process.pid}`
  );
  try { fs.rmSync(stagingDir, { recursive: true, force: true }); } catch (_) { /* ignore */ }
  fs.mkdirSync(stagingDir, { recursive: true });

  await extractZip(zipPath, { dir: stagingDir });

  const stagedExe = findGameExecutable(stagingDir);
  if (!stagedExe) {
    try { fs.rmSync(stagingDir, { recursive: true, force: true }); } catch (_) { /* ignore */ }
    throw new Error('Downloaded package does not contain the NeonVelocity game executable');
  }
  const stagedExeRel = path.relative(stagingDir, stagedExe);

  const stamp = new Date().toISOString().replace(/[:.]/g, '-');
  const backupDir = `${path.resolve(installDir)}.backup-${stamp}`;
  const hadExisting = fs.existsSync(installDir) && fs.readdirSync(installDir).length > 0;

  let movedExisting = false;
  try {
    if (hadExisting) {
      fs.renameSync(installDir, backupDir);
      movedExisting = true;
    }
    fs.renameSync(stagingDir, installDir);
  } catch (err) {
    // roll back
    try {
      if (movedExisting && fs.existsSync(backupDir) && !fs.existsSync(installDir)) {
        fs.renameSync(backupDir, installDir);
      }
    } catch (_) { /* ignore */ }
    try { fs.rmSync(stagingDir, { recursive: true, force: true }); } catch (_) { /* ignore */ }
    throw new Error(
      'Could not install (is the game still running?): ' + err.message
    );
  }

  if (movedExisting) {
    try { fs.rmSync(backupDir, { recursive: true, force: true }); } catch (_) { /* keep backup */ }
  }

  const finalExe = path.join(path.resolve(installDir), stagedExeRel);
  return {
    exePath: fs.existsSync(finalExe) ? finalExe : findGameExecutable(installDir),
    exeRelPath: stagedExeRel.split(path.sep).join('/'),
  };
}

// ------------------------------------------------------------- orchestrator
async function downloadAndInstallUpdate(options) {
  const { manifestUrl, installDir, currentVersion, extractor, onProgress, force } = options || {};
  if (!installDir) throw new Error('No install directory configured');
  const progress = onProgress || (() => {});

  const manifest = await fetchManifest(manifestUrl);
  const resolved = resolvePlatform(manifest, platformKey());
  if (!resolved.entry || !resolved.entry.url) {
    throw new Error(`No download available for platform ${platformKey()} in manifest v${manifest.version}`);
  }
  if (!force && !isNewer(manifest.version, currentVersion)) {
    return { status: 'uptodate', manifest, platformKey: resolved.key };
  }

  const tmpDir = fs.mkdtempSync(path.join(os.tmpdir(), 'neon-velocity-update-'));
  const zipPath = path.join(tmpDir, 'game.zip');
  try {
    progress(0.02, `Downloading v${manifest.version} (${(resolved.entry.size / 1048576).toFixed(0)} MB)...`);
    const result = await downloadFile(resolved.entry.url, zipPath, {
      expectedSha256: resolved.entry.sha256,
      expectedSize: resolved.entry.size || 0,
      onProgress: ({ fraction }) => progress(0.02 + fraction * 0.83, `Downloading v${manifest.version}...`),
    });
    progress(0.88, 'Verifying and extracting...');
    const installed = await installGameZip(zipPath, installDir, extractor);
    writeInstalledVersion(installDir, manifest.version, installed.exeRelPath);
    progress(1, `Installed v${manifest.version}`);
    return {
      status: 'installed',
      manifest,
      platformKey: resolved.key,
      fallbackUsed: resolved.fallbackUsed,
      sha256: result.sha256,
      verified: result.verified,
      exePath: installed.exePath,
      exeRelPath: installed.exeRelPath,
      version: manifest.version,
    };
  } finally {
    try { fs.rmSync(tmpDir, { recursive: true, force: true }); } catch (_) { /* ignore */ }
  }
}

module.exports = {
  DEFAULT_MANIFEST_URL,
  RELEASES_API_URL,
  REPO_URL,
  parseVersion,
  compareVersions,
  isNewer,
  platformKeyFor,
  platformKey,
  resolvePlatform,
  validateManifest,
  fetchJson,
  fetchManifest,
  fetchManifestFromReleasesApi,
  downloadFile,
  findGameExecutable,
  readInstalledVersion,
  writeInstalledVersion,
  installGameZip,
  downloadAndInstallUpdate,
};
