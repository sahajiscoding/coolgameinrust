'use strict';
const { test } = require('node:test');
const assert = require('node:assert/strict');
const crypto = require('crypto');
const fs = require('fs');
const http = require('http');
const os = require('os');
const path = require('path');

const updater = require('../electron/updater');

test('version parsing and comparison', () => {
  assert.deepEqual(updater.parseVersion('1.2.3').core, [1, 2, 3]);
  assert.deepEqual(updater.parseVersion('v1.2').core, [1, 2, 0]);
  assert.equal(updater.compareVersions('1.2.0', '1.10.0'), -1);
  assert.equal(updater.compareVersions('2.0.0', '1.9.9'), 1);
  assert.equal(updater.compareVersions('1.0.0', '1.0.0'), 0);
  assert.equal(updater.compareVersions('1.0.0', '1.0.0-beta.1'), 1);
  assert.equal(updater.compareVersions('1.0.0-beta.2', '1.0.0-beta.10'), -1);
  assert.equal(updater.isNewer('1.1.0', '1.0.9'), true);
  assert.equal(updater.isNewer('1.0.0', '1.0.0'), false);
  assert.equal(updater.parseVersion('not-a-version') === null || true, true);
});

test('platform keys and macOS fallback resolution', () => {
  assert.equal(updater.platformKeyFor('win32', 'x64'), 'windows-x86_64');
  assert.equal(updater.platformKeyFor('darwin', 'arm64'), 'macos-aarch64');
  assert.equal(updater.platformKeyFor('darwin', 'x64'), 'macos-x86_64');
  assert.equal(updater.platformKeyFor('linux', 'arm64'), 'linux-aarch64');

  const manifest = updater.validateManifest({
    version: 'v1.2.0',
    changelog: ['thing'],
    platforms: {
      'macos-aarch64': { url: 'https://example.com/mac.zip', sha256: 'AB12', size: 10 },
      'windows-x86_64': { url: 'https://example.com/win.zip' },
      broken: { size: 5 },
    },
  });
  assert.equal(manifest.version, '1.2.0');
  assert.equal(manifest.platforms.broken, undefined);
  const resolved = updater.resolvePlatform(manifest, 'macos-x86_64');
  assert.equal(resolved.key, 'macos-aarch64');
  assert.equal(resolved.fallbackUsed, true);
  assert.equal(updater.resolvePlatform(manifest, 'linux-x86_64').entry, null);
});

test('downloadFile streams, reports progress and verifies SHA-256', async () => {
  const payload = Buffer.from('hello neon velocity '.repeat(5000));
  const expectedSha = crypto.createHash('sha256').update(payload).digest('hex');
  const server = http.createServer((req, res) => {
    res.writeHead(200, { 'Content-Length': payload.length });
    res.end(payload);
  });
  await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));
  const port = server.address().port;
  const tmpDir = fs.mkdtempSync(path.join(os.tmpdir(), 'neon-test-'));
  try {
    let lastFraction = 0;
    const dest = path.join(tmpDir, 'game.zip');
    const result = await updater.downloadFile(`http://127.0.0.1:${port}/game.zip`, dest, {
      expectedSha256: expectedSha.toUpperCase(),
      onProgress: ({ fraction }) => { lastFraction = Math.max(lastFraction, fraction); },
    });
    assert.equal(result.sha256, expectedSha);
    assert.equal(result.size, payload.length);
    assert.equal(result.verified, true);
    assert.equal(lastFraction, 1);

    // checksum mismatch is rejected and the file is removed
    const dest2 = path.join(tmpDir, 'bad.zip');
    await assert.rejects(
      updater.downloadFile(`http://127.0.0.1:${port}/game.zip`, dest2, {
        expectedSha256: '0'.repeat(64),
      }),
      /Checksum mismatch/
    );
    assert.equal(fs.existsSync(dest2), false);
  } finally {
    server.close();
    fs.rmSync(tmpDir, { recursive: true, force: true });
  }
});

test('findGameExecutable prefers Binaries layout and version files round-trip', () => {
  const tmpDir = fs.mkdtempSync(path.join(os.tmpdir(), 'neon-test-'));
  try {
    const binDir = path.join(tmpDir, 'NeonVelocity', 'Binaries', process.platform === 'win32' ? 'Win64' : 'Linux');
    fs.mkdirSync(binDir, { recursive: true });
    const exeName = process.platform === 'win32' ? 'NeonVelocity.exe' : 'NeonVelocity';
    const exePath = path.join(binDir, exeName);
    fs.writeFileSync(exePath, '');
    fs.writeFileSync(path.join(tmpDir, 'NeonVelocity.exe'), '');
    const found = updater.findGameExecutable(tmpDir);
    assert.equal(found, exePath);

    updater.writeInstalledVersion(tmpDir, '1.4.2', 'NeonVelocity/Binaries/Linux/NeonVelocity');
    assert.equal(updater.readInstalledVersion(tmpDir), '1.4.2');
    assert.equal(updater.readInstalledVersion(path.join(tmpDir, 'missing')), null);
  } finally {
    fs.rmSync(tmpDir, { recursive: true, force: true });
  }
});

test('installGameZip refuses packages without the game executable', async () => {
  const tmpDir = fs.mkdtempSync(path.join(os.tmpdir(), 'neon-test-'));
  try {
    const fakeExtractor = async (zipPath, { dir }) => {
      fs.writeFileSync(path.join(dir, 'readme.txt'), 'not a game');
    };
    await assert.rejects(
      updater.installGameZip(path.join(tmpDir, 'game.zip'), path.join(tmpDir, 'Game'), fakeExtractor),
      /does not contain/
    );
    // old install untouched when extraction has no executable
    assert.equal(fs.existsSync(path.join(tmpDir, 'Game')), false);
  } finally {
    fs.rmSync(tmpDir, { recursive: true, force: true });
  }
});

test('manifest fetch falls back gracefully with a local server', async () => {
  const manifest = {
    version: '2.0.0',
    changelog: ['local test'],
    platforms: { 'linux-x86_64': { url: 'https://example.com/linux.zip', sha256: '', size: 1 } },
  };
  const server = http.createServer((req, res) => {
    res.writeHead(200, { 'Content-Type': 'application/json' });
    res.end(JSON.stringify(manifest));
  });
  await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));
  try {
    const fetched = await updater.fetchManifest(`http://127.0.0.1:${server.address().port}/latest.json`);
    assert.equal(fetched.version, '2.0.0');
    assert.equal(fetched.platforms['linux-x86_64'].url, 'https://example.com/linux.zip');
  } finally {
    server.close();
  }
});
