const fs = require('fs');
const path = require('path');
const crypto = require('crypto');

const t = require('./theme');

function sha256File(filePath) {
  return new Promise((resolve, reject) => {
    const hash = crypto.createHash('sha256');
    const stream = fs.createReadStream(filePath);
    stream.on('error', reject);
    stream.on('data', chunk => hash.update(chunk));
    stream.on('end', () => resolve(hash.digest('hex')));
  });
}

function getManifestPath(projectName) {
  return path.join(t.getDevDir(projectName), '.emtypyie-manifest.json');
}

function loadManifest(projectName) {
  try {
    return JSON.parse(fs.readFileSync(getManifestPath(projectName), 'utf8'));
  } catch {
    return null;
  }
}

async function generateManifest(projectName, projectMeta) {
  const tracked = projectMeta.integrity?.files;
  const devDir = t.getDevDir(projectName);
  if (!tracked || !fs.existsSync(devDir)) return;

  const files = [];
  for (const { path: filePath, sha256, size } of tracked) {
    const fullPath = path.join(devDir, filePath);
    if (!fs.existsSync(fullPath)) continue;
    files.push({
      path: filePath,
      sha256: await sha256File(fullPath),
      size: fs.statSync(fullPath).size,
      expectedSha256: sha256,
      expectedSize: size
    });
  }

  const manifest = {
    project: projectName,
    version: projectMeta.version,
    installedAt: new Date().toISOString(),
    files
  };
  manifest.manifestSha256 = crypto.createHash('sha256').update(JSON.stringify(manifest)).digest('hex');
  fs.writeFileSync(getManifestPath(projectName), JSON.stringify(manifest, null, 2));
}

async function verifyProject(projectName, quick = false) {
  const manifest = loadManifest(projectName);
  if (!manifest) {
    return { ok: false, error: `No manifest found. Run /get ${projectName} first.` };
  }

  const devDir = t.getDevDir(projectName);
  const results = { ok: true, checked: 0, mismatched: [], missing: [] };

  for (const fileInfo of manifest.files) {
    const fullPath = path.join(devDir, fileInfo.path);
    
    if (!fs.existsSync(fullPath)) {
      results.missing.push(fileInfo.path);
      results.ok = false;
      continue;
    }

    const stats = fs.statSync(fullPath);
    if (stats.size !== fileInfo.size) {
      results.mismatched.push({ path: fileInfo.path, reason: 'size mismatch' });
      results.ok = false;
      continue;
    }

    if (!quick) {
      const hash = await sha256File(fullPath);
      if (hash !== fileInfo.sha256) {
        results.mismatched.push({ path: fileInfo.path, reason: 'hash mismatch' });
        results.ok = false;
      }
    }
    results.checked++;
  }

  return results;
}

function showVerifyResults(results, projectName) {
  if (results.error) {
    console.log(t.retroWarn(`  ${projectName}: ${results.error}`));
  } else if (results.ok) {
    console.log(t.retro(`  ${t.retro('✓')} ${projectName}: All ${results.checked} files verified OK`));
  } else {
    console.log(t.retroErr(`  ${t.retroErr('✗')} ${projectName}: Integrity check FAILED`));
    if (results.missing.length > 0) {
      console.log(t.retroWarn(`  Missing files (${results.missing.length}):`));
      for (const f of results.missing) console.log(t.retroWarn(`    - ${f}`));
    }
    if (results.mismatched.length > 0) {
      console.log(t.retroWarn(`  Mismatched files (${results.mismatched.length}):`));
      for (const f of results.mismatched) console.log(t.retroWarn(`    - ${f.path} (${f.reason})`));
    }
    console.log();
    console.log(t.retroWarn(`  ${projectName} has been tampered. Please run /${projectName} rebuild for smooth experience`));
  }
}

module.exports = { loadManifest, generateManifest, verifyProject, showVerifyResults };
