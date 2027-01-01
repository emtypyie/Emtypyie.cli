const fs = require('fs');
const path = require('path');
const { execSync, spawnSync } = require('child_process');
const t = require('./theme');
const runtime = require('./install-runtime');

function isCommandAvailable(cmd) {
  try {
    execSync(`${cmd} --version`, { stdio: 'ignore', timeout: 3000 });
    return true;
  } catch {
    return false;
  }
}

async function installPythonDeps(deps, projectName) {
  if (!deps.length) return true;
  const devDir = t.getDevDir(projectName);
  const reqPath = path.join(devDir, 'requirements.txt');
  
  console.log(t.retroDim('  Installing Python dependencies...'));
  try {
    await runtime.ensurePython({ quiet: true });
    fs.mkdirSync(devDir, { recursive: true });
    fs.writeFileSync(reqPath, deps.join('\n'));
    execSync(`"${runtime.getPythonExecutable()}" -m pip install -r "${reqPath}" -q`, { 
      stdio: 'pipe', 
      timeout: 120000 
    });
    console.log(t.retro('  Python dependencies installed.'));
    return true;
  } catch {
    console.log(t.retroWarn('  pip install had issues.'));
    return false;
  }
}

async function installNpmDeps(deps, projectName) {
  if (!deps.length) return true;
  const devDir = t.getDevDir(projectName);
  
  console.log(t.retroDim('  Installing Node.js dependencies...'));
  try {
    const pkgPath = path.join(devDir, 'package.json');
    let pkg = { dependencies: {} };
    if (fs.existsSync(pkgPath)) {
      pkg = JSON.parse(fs.readFileSync(pkgPath, 'utf8'));
    }
    pkg.dependencies = pkg.dependencies || {};
    for (const dep of deps) {
      const at = dep.indexOf('@', 1); // skip the @ of a scoped package
      pkg.dependencies[at > 0 ? dep.slice(0, at) : dep] = at > 0 ? dep.slice(at + 1) : 'latest';
    }
    fs.mkdirSync(devDir, { recursive: true });
    fs.writeFileSync(pkgPath, JSON.stringify(pkg, null, 2));
    
    execSync('npm install', { cwd: devDir, stdio: 'pipe', timeout: 120000 });
    console.log(t.retro('  Node.js dependencies installed.'));
    return true;
  } catch {
    console.log(t.retroWarn('  npm install had issues.'));
    return false;
  }
}

function checkSystemDeps(deps) {
  if (!deps.length) return true;
  
  console.log(t.retroDim('  Checking system dependencies...'));
  const missing = [];
  for (const dep of deps) {
    if (!isCommandAvailable(dep)) {
      missing.push(dep);
    }
  }
  
  if (missing.length > 0) {
    console.log(t.retroWarn(`  Missing system dependencies: ${missing.join(', ')}`));
    return false;
  }
  
  console.log(t.retro('  All system dependencies satisfied.'));
  return true;
}

async function handleDepsCommand(projectName, proj, action = 'install') {
  switch (action) {
    case 'install':
      await depsInstall(projectName, proj);
      break;
    case 'update':
      await depsUpdate(projectName, proj);
      break;
    case 'list':
      depsList(proj);
      break;
    case 'check':
      await depsCheck(projectName, proj);
      break;
    default:
      console.log(t.retroErr(`  Unknown deps action: ${action}`));
      console.log(t.retroDim('  Available: install, update, list, check'));
  }
}

async function depsInstall(projectName, proj) {
  console.log();
  console.log(t.retroDim('  \u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501'));
  console.log(t.retro(`  Installing dependencies for ${t.retroAccent(proj.name || projectName)}`));
  console.log(t.retroDim('  \u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501\u2501'));
  console.log();

  let allOk = true;
  
  if (proj.dependencies?.python) {
    allOk = await installPythonDeps(proj.dependencies.python, projectName) && allOk;
  }
  
  if (proj.dependencies?.npm) {
    allOk = await installNpmDeps(proj.dependencies.npm, projectName) && allOk;
  }
  
  if (proj.dependencies?.system) {
    allOk = checkSystemDeps(proj.dependencies.system) && allOk;
  }
  
  console.log();
  if (allOk) {
    console.log(t.retro('  \u2714 All dependencies installed.'));
  } else {
    console.log(t.retroWarn('  Some dependencies had issues (see above).'));
  }
  console.log();
}

async function depsUpdate(projectName, proj) {
  console.log(t.retroDim('  Updating dependencies...'));
  
  if (proj.dependencies?.npm) {
    const devDir = t.getDevDir(projectName);
    try {
      execSync('npm update', { cwd: devDir, stdio: 'pipe', timeout: 120000 });
      console.log(t.retro('  Node.js dependencies updated.'));
    } catch {
      console.log(t.retroWarn('  npm update had issues.'));
    }
  }
  
  if (proj.dependencies?.python) {
    const devDir = t.getDevDir(projectName);
    const reqPath = path.join(devDir, 'requirements.txt');
    if (fs.existsSync(reqPath)) {
      try {
        await runtime.ensurePython({ quiet: true });
        execSync(`"${runtime.getPythonExecutable()}" -m pip install --upgrade -r "${reqPath}" -q`, { 
          stdio: 'pipe', 
          timeout: 120000 
        });
        console.log(t.retro('  Python dependencies updated.'));
      } catch {
        console.log(t.retroWarn('  pip upgrade had issues.'));
      }
    }
  }
  
  console.log();
}

function depsList(proj) {
  console.log();
  console.log(t.retroDim('  \u2503 Dependencies \u2503'));
  console.log();
  
  if (proj.dependencies?.python) {
    console.log(t.retro('  Python:'));
    for (const dep of proj.dependencies.python) {
      console.log(t.retroDim(`    ${dep}`));
    }
  }
  
  if (proj.dependencies?.npm) {
    console.log(t.retro('  Node.js:'));
    for (const dep of proj.dependencies.npm) {
      console.log(t.retroDim(`    ${dep}`));
    }
  }
  
  if (proj.dependencies?.system) {
    console.log(t.retro('  System:'));
    for (const dep of proj.dependencies.system) {
      const status = isCommandAvailable(dep) ? t.retro('✓') : t.retroErr('✗');
      console.log(t.retroDim(`    ${status} ${dep}`));
    }
  }
  
  if (proj.dependencies?.cargo) {
    console.log(t.retro('  Rust (Cargo):'));
    for (const dep of proj.dependencies.cargo) {
      console.log(t.retroDim(`    ${dep}`));
    }
  }
  
  console.log();
}

// Names from deps that are not installed in the local Python. One interpreter start for the lot.
function missingPythonDeps(deps) {
  const script = [
    'import sys, importlib.metadata as m',
    'for d in sys.argv[1:]:',
    '    try: m.version(d)',
    '    except m.PackageNotFoundError: print(d)'
  ].join('\n');
  const res = spawnSync(runtime.getPythonExecutable(), ['-c', script, ...deps], { encoding: 'utf8' });
  return res.status === 0 ? res.stdout.split(/\r?\n/).filter(Boolean) : deps;
}

async function depsCheck(projectName, proj) {
  console.log();
  console.log(t.retroDim('  \u2503 Dependency Check \u2503'));
  console.log();

  const devDir = t.getDevDir(projectName);
  let allOk = true;
  const report = (ok, label) => {
    console.log(t.retroDim(`  ${ok ? t.retro('✓') : t.retroErr('✗')} ${label}${ok ? '' : ' (not installed)'}`));
    if (!ok) allOk = false;
  };

  for (const dep of proj.dependencies?.system || []) report(isCommandAvailable(dep), dep);

  if (proj.dependencies?.npm) {
    let installed = null;
    try { installed = JSON.parse(fs.readFileSync(path.join(devDir, 'package.json'), 'utf8')).dependencies || {}; } catch {}
    if (installed) {
      for (const [name, version] of Object.entries(installed)) {
        report(fs.existsSync(path.join(devDir, 'node_modules', name, 'package.json')), `${name}@${version}`);
      }
    } else {
      console.log(t.retroWarn('  No package.json found'));
      allOk = false;
    }
  }

  const reqPath = path.join(devDir, 'requirements.txt');
  if (proj.dependencies?.python && fs.existsSync(reqPath)) {
    await runtime.ensurePython({ quiet: true });
    const lines = fs.readFileSync(reqPath, 'utf8').split('\n').map(l => l.trim()).filter(l => /^[a-z0-9]/i.test(l));
    const nameOf = (line) => line.match(/^[\w.-]+/)[0];
    const missing = new Set(missingPythonDeps(lines.map(nameOf)));
    for (const line of lines) report(!missing.has(nameOf(line)), line);
  }

  console.log();
  if (allOk) {
    console.log(t.retro('  All dependencies satisfied.'));
  } else {
    console.log(t.retroWarn(`  Some dependencies missing. Run /${projectName} deps install`));
  }
  console.log();
}

module.exports = { handleDepsCommand };
