const fs = require('fs');
const path = require('path');
const { execSync } = require('child_process');
const http = require('./http');
const t = require('./theme');
const { version: CURRENT } = require('../package.json');

const RELEASE_URL = 'https://api.github.com/repos/emtypyie/Emtypyie.cli/releases/latest';
// Shared with the C CLI. Keeps GitHub to one request a day.
const CACHE_PATH = path.join(t.CONFIG_DIR, 'update-check.json');
const CACHE_MS = 24 * 60 * 60 * 1000;

const numbers = (v) => String(v).replace(/^v/i, '').split('-')[0].split('.').map(n => parseInt(n, 10) || 0);

function isNewer(a, b) {
  const pa = numbers(a);
  const pb = numbers(b);
  for (let i = 0; i < Math.max(pa.length, pb.length); i++) {
    const diff = (pa[i] || 0) - (pb[i] || 0);
    if (diff) return diff > 0;
  }
  return false;
}

async function latestVersion() {
  try {
    const cache = JSON.parse(fs.readFileSync(CACHE_PATH, 'utf8'));
    const age = Date.now() - cache.checkedAt;
    if (age >= 0 && age < CACHE_MS) return cache.latest;
  } catch {}

  let latest = '';
  try {
    const release = await http.getJson(RELEASE_URL, {
      timeout: 3000,
      headers: { Accept: 'application/vnd.github+json' }
    });
    latest = String(release.tag_name || '').replace(/^v/i, '');
  } catch {}
  // Failures are cached too, so working offline is not slowed down by every command.
  try {
    fs.mkdirSync(t.CONFIG_DIR, { recursive: true });
    fs.writeFileSync(CACHE_PATH, JSON.stringify({ checkedAt: Date.now(), latest }));
  } catch {}
  return latest;
}

// Resolves with the newer version, or null. Never rejects.
async function check() {
  const latest = await latestVersion();
  return latest && isNewer(latest, CURRENT) ? latest : null;
}

function printNotice(latest) {
  if (!latest) return;
  console.log();
  console.log(t.retroWarn(`  A new Version Of Emtypyie.cli is Available v${CURRENT} ---> v${latest}`));
  console.log(t.retroDim('  Run ') + t.retro('emtypyie --upgrade') + t.retroDim(' to update and restart'));
  console.log();
}

async function selfUpdate() {
  console.log(t.retro('  Updating emtypyie...'));
  try {
    execSync('npm update -g emtypyie-cli', { stdio: 'inherit' });
  } catch {
    console.log(t.retroErr('  Update failed. Try: npm update -g emtypyie-cli'));
    return false;
  }
  await require('./install-runtime').ensurePython();
  console.log(t.retro('  Update complete!'));
  return true;
}

module.exports = { check, printNotice, selfUpdate, isNewer };
