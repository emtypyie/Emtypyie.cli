const fs = require('fs');
const path = require('path');
const http = require('./http');

const CDN_BASE = 'https://cdn.emtypyie.in/dev';

// A dev-cdn/ folder at the repo root takes priority over the CDN when developing.
const LOCAL_CDN_PATH = path.resolve(__dirname, '..', '..', '..', '..', 'dev-cdn');

function readLocal(relPath) {
  try {
    return fs.readFileSync(path.join(LOCAL_CDN_PATH, relPath), 'utf8');
  } catch {
    return null;
  }
}

async function fetchText(relPath) {
  return readLocal(relPath) ?? http.getText(`${CDN_BASE}/${relPath}`);
}

async function fetchJson(relPath) {
  const local = readLocal(relPath);
  if (local !== null) {
    try { return JSON.parse(local); } catch {}
  }
  try {
    return await http.getJson(`${CDN_BASE}/${relPath}`);
  } catch (err) {
    throw new Error(err.statusCode === 404
      ? 'Failed to fetch data from cdn.emtypyie.in - use /list to see if it actually exists'
      : 'Cdn network error');
  }
}

async function fetchProjectList() {
  const list = await fetchJson('meta.json');
  const projects = Array.isArray(list) ? list : (list.projects || []);
  return projects.map(p => (typeof p === 'string' ? { name: p } : p));
}

const fetchProject = (name) => fetchJson(`${encodeURIComponent(name)}/metadata.json`);
const fetchTemplate = (name) => fetchJson(`templates/${encodeURIComponent(name)}/metadata.json`);

// Project files may live in <name>/.emtypyie/ or directly in <name>/. Null when neither exists.
async function fetchProjectFile(name, file) {
  const dir = encodeURIComponent(name);
  for (const relPath of [`${dir}/.emtypyie/${file}`, `${dir}/${file}`]) {
    try { return await fetchText(relPath); } catch {}
  }
  return null;
}

module.exports = { fetchProjectList, fetchProject, fetchTemplate, fetchProjectFile };
