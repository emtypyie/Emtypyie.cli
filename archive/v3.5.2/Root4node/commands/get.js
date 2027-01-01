const fs = require('fs');
const path = require('path');
const { spawnSync } = require('child_process');

const t = require('./theme');
const http = require('./http');
const verify = require('./verify');
const installtxt = require('./installtxt');
const wizard = require('./wizard');
const runtime = require('./install-runtime');

const { BAR_WIDTH } = installtxt;
const NOT_FOUND_MSG = 'installation scripts not found. if this an error please create a issue at emtypyie.in/issue';

function formatSpeed(bytesPerSec) {
  return bytesPerSec > 1024 * 1024
    ? (bytesPerSec / (1024 * 1024)).toFixed(1) + 'mb/s'
    : Math.max(1, Math.round(bytesPerSec / 1024)) + 'kb/s';
}

async function download(url, dest) {
  const start = Date.now();
  const elapsed = () => Math.max(0.1, (Date.now() - start) / 1000);
  let received = 0;
  let lastDraw = 0;
  await http.downloadFile(url, dest, (downloaded, total) => {
    received = downloaded;
    if (Date.now() - lastDraw < 50) return; // at most 20 redraws a second
    lastDraw = Date.now();
    const speed = downloaded / elapsed();
    const pct = total
      ? Math.min(100, Math.floor((downloaded / total) * 100))
      : Math.min(95, Math.floor(downloaded / 1024 / 256));
    const eta = total ? `  ${((total - downloaded) / speed).toFixed(1)}sec` : '';
    process.stdout.write(`\r  ${'-'.repeat(Math.round(BAR_WIDTH * pct / 100))}> ${pct}%  ${formatSpeed(speed)}${eta}   `);
  });
  process.stdout.write(`\r  ${'-'.repeat(BAR_WIDTH)}> 100%  ${formatSpeed(received / elapsed())}  ${elapsed().toFixed(1)}sec   \n`);
}

function runCommand(cmd, cwd) {
  console.log(t.retroDim(`  $ ${cmd}`));
  const res = spawnSync(cmd, { shell: true, stdio: 'inherit', cwd, timeout: 0 });
  if (res.error) throw res.error;
  if (res.status !== 0) throw new Error(`exit code ${res.status}`);
}

// Runs the install wizard. Resolves to true once the project is installed.
async function install(name, project, rl) {
  await installtxt.animatedStep('Fetching Metadata', () => project);
  let script = await installtxt.animatedStep('Interpreting Installation Script', () => installtxt.load(name));

  if (!script) {
    console.log(t.retroErr(`  ${NOT_FOUND_MSG}`));
    return false;
  }

  console.log(t.retroDim(`  ${script.name} v${script.version}`));

  wizard.begin(rl);
  const license = await installtxt.loadLicense(name);
  console.log();
  if (license) {
    console.log(license.trim().split('\n').map(l => t.retroDim('  ' + l)).join('\n'));
    console.log();
  } else {
    console.log(t.retroWarn('  (No license file bundled with this project.)'));
    console.log();
  }

  const wantsInstall = await wizard.confirmYN(t.retro('Do you want to install? [Y/yes/N/No] >>'));
  if (!wantsInstall) {
    console.log(t.retroErr('  Installation aborted.'));
    wizard.end(rl);
    return false;
  }

  const target = await wizard.askChoice(t.retro('Install location? [L]ocal / [G]lobal >>'), { l: 'local', g: 'global' });
  let devDir = t.getDevDir(name);
  if (target === 'l') {
    devDir = await wizard.askLine(t.retro(`Install directory [${devDir}]:`), devDir);
  }

  console.log();
  console.log(t.retroDim('  ┃ Summary ┃'));
  console.log(t.retroDim('  Project : ') + t.retroAccent(script.name || name));
  console.log(t.retroDim('  Version : ') + t.retro(script.version || project.version || 'latest'));
  console.log(t.retroDim('  Target  : ') + t.retro(target === 'l' ? 'local' : 'global'));
  console.log(t.retroDim('  Path    : ') + t.retro(devDir));
  console.log();

  const confirmed = await wizard.pressEnterOrEsc();
  wizard.end(rl);
  if (!confirmed) {
    console.log(t.retroErr('  Installation aborted.'));
    return false;
  }

  fs.mkdirSync(devDir, { recursive: true });
  if (project.download) {
    const dest = path.join(devDir, project.filename || `${name}-setup.exe`);
    process.stdout.write('>> Downloading files\n');
    try {
      await download(project.download, dest);
    } catch (err) {
      console.log(t.retroErr(`  Download failed: ${err.message}`));
      return false;
    }
  } else {
    await installtxt.animatedStep('Downloading files', () => null, 'no remote package (skipped)');
  }

  // A script shipped inside the download wins over the one on the CDN.
  for (const rel of ['.emtypyie/installation.txt', 'installation.txt']) {
    const bundled = path.join(devDir, rel);
    if (!fs.existsSync(bundled)) continue;
    script = installtxt.parse(fs.readFileSync(bundled, 'utf8'));
    break;
  }

  await runtime.ensurePython({ quiet: true });

  await installtxt.animatedStep('Running Build Scripts', async () => {
    for (const cmd of [...script.deps, ...script.build, ...script.install]) runCommand(cmd, devDir);
  });

  if (script.start.length) {
    process.stdout.write('>> Starting\n');
    let pct = 0;
    while (pct < 100) {
      pct = Math.min(100, pct + 10);
      process.stdout.write(`\r  ${'.'.repeat(Math.round(BAR_WIDTH * pct / 100))}> ${pct}%   `);
      await new Promise(r => setTimeout(r, 90));
    }
    process.stdout.write('\n');
    for (const cmd of script.start) {
      try {
        runCommand(cmd, devDir);
      } catch (err) {
        console.log(t.retroWarn(`  Start command failed: ${err.message}`));
      }
    }
  }

  await verify.generateManifest(name, project);

  console.log();
  console.log(t.retro('  ✔ Done.'));
  console.log();
  return true;
}

module.exports = { install };
