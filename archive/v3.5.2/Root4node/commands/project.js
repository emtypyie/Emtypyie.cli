const fs = require('fs');
const fetch = require('./fetch');
const getCommand = require('./get');
const verify = require('./verify');
const deps = require('./deps');
const t = require('./theme');

async function handleProjectSubcommand(name, subcommand, args, rl) {
  const proj = await fetch.fetchProject(name);

  switch (subcommand.replace(/^-+/, '').toLowerCase()) {
    case 'upgrade':
      await upgradeProject(name, proj, rl);
      break;
    case 'v':
    case 'version':
      showProjectVersion(name, proj);
      break;
    case 'rebuild':
      console.log(t.retro(`  Rebuilding ${t.retroAccent(name)}...`));
      console.log();
      if (await reinstall(name, proj, rl)) console.log(t.retro('  Rebuild complete!\n'));
      break;
    case 'verify':
      verify.showVerifyResults(await verify.verifyProject(name), name);
      break;
    case 'deps':
      await deps.handleDepsCommand(name, proj, args[0]);
      break;
    case 'info':
      showProjectInfo(name, proj);
      break;
    default:
      console.log(t.retroErr(`  Unknown subcommand: ${subcommand}`));
      console.log(t.retroDim('  Available: --upgrade, -v, rebuild, verify, deps, info'));
  }
}

// Deletes the local copy, if any, and installs again. Resolves to true on success.
async function reinstall(name, proj, rl) {
  if (removeFiles(name)) console.log(t.retroDim('  Removed old files.'));
  return getCommand.install(name, proj, rl);
}

function removeFiles(name) {
  const dir = t.getDevDir(name);
  if (!fs.existsSync(dir)) return false;
  fs.rmSync(dir, { recursive: true, force: true });
  return true;
}

async function upgradeProject(name, proj, rl) {
  console.log(t.retro(`  Checking for updates to ${t.retroAccent(proj.name || name)}...`));
  const current = verify.loadManifest(name)?.version || 'unknown';
  const latest = proj.version || 'unknown';

  if (current === latest) {
    console.log(t.retro(`  ${t.retro('✓')} Already at latest version (${current})`));
    return;
  }

  console.log(t.retroWarn(`  Update available: ${current} ---> ${latest}`));
  console.log(t.retro('  Re-downloading...'));
  if (await reinstall(name, proj, rl)) console.log(t.retro(`  ${t.retro('✓')} Upgraded to ${latest}`));
}

function showProjectVersion(name, proj) {
  console.log();
  console.log(t.retroDim('  \u2503 ') + t.retroAccent(proj.name || name) + t.retroDim(' \u2503'));
  console.log(t.retroDim('  Version: ') + t.retro(proj.version || 'latest'));
  if (proj.packageManagers) {
    console.log();
    console.log(t.retroDim('  Package Managers:'));
    for (const [pm, info] of Object.entries(proj.packageManagers)) {
      console.log(t.retroDim(`    ${pm}: ${info.installCmd} (v${info.version || 'latest'})`));
    }
  }
  console.log();
}

function showProjectInfo(name, proj) {
  console.log();
  console.log(t.retroDim('  \u2503 ') + t.retroAccent(proj.name || name) + t.retroDim(' \u2503'));
  console.log(t.retroDim('  Description: ') + t.retro(proj.description || 'N/A'));
  console.log(t.retroDim('  Version:     ') + t.retro(proj.version || 'latest'));
  console.log(t.retroDim('  Repo:        ') + t.retroAccent(proj.repo || 'N/A'));
  console.log(t.retroDim('  Download:    ') + t.retroDim(proj.download || 'N/A'));
  
  if (proj.techStack && proj.techStack.length > 0) {
    console.log();
    console.log(t.retroDim('  Tech Stack:'));
    for (const tech of proj.techStack) {
      const req = tech.required ? t.retroWarn(' (required)') : t.retroDim(' (optional)');
      console.log(t.retroDim(`    ${tech.name} ${tech.version}${req}`));
    }
  }
  
  if (proj.dependencies) {
    console.log();
    console.log(t.retroDim('  Dependencies:'));
    for (const [type, deps] of Object.entries(proj.dependencies)) {
      if (Array.isArray(deps) && deps.length > 0) {
        console.log(t.retroDim(`    ${type}: ${deps.join(', ')}`));
      }
    }
  }
  
  if (proj.integrity) {
    console.log();
    console.log(t.retroDim('  Integrity: ') + t.retro(`${proj.integrity.files?.length || 0} files tracked`));
  }
  
  if (proj.installScripts) {
    console.log();
    console.log(t.retroDim('  Install Scripts:'));
    for (const [phase, script] of Object.entries(proj.installScripts)) {
      if (script) console.log(t.retroDim(`    ${phase}: ${script}`));
    }
  }
  
  if (proj.info) {
    console.log();
    console.log(proj.info.trim().split('\n').map(l => `  ${l}`).join('\n'));
  }
  console.log();
}

module.exports = { handleProjectSubcommand, reinstall, removeFiles, showProjectInfo };
