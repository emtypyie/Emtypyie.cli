const fetch = require('./fetch');

const BAR_WIDTH = 34;
const sleep = (ms) => new Promise(r => setTimeout(r, ms));

function parse(text) {
  const lines = text.split(/\r?\n/).map(l => l.trim()).filter(Boolean);
  const first = lines.shift() || '';
  const m = first.match(/^(.*?)\s+v?([\w.\-]+)$/);
  const steps = { deps: [], build: [], install: [], start: [] };
  for (const line of lines) {
    const tag = line.match(/^\[([a-z]+)\]\s*(.+)$/i);
    const list = tag && steps[tag[1].toLowerCase()];
    if (list) list.push(tag[2].trim());
  }
  return { name: m ? m[1].trim() : first, version: m ? m[2] : '', ...steps };
}

async function load(name) {
  const text = await fetch.fetchProjectFile(name, 'installation.txt');
  return text === null ? null : parse(text);
}

const loadLicense = (name) => fetch.fetchProjectFile(name, 'LICENSE');

async function animatedStep(label, work, note = '') {
  process.stdout.write(`>> ${label}\n`);
  let done = false;
  const result = Promise.resolve().then(work).finally(() => { done = true; });
  result.catch(() => {}); // re-thrown by the await below
  let pct = 0;
  while (!done) {
    pct = Math.min(92, pct + 4 + Math.floor(Math.random() * 9));
    process.stdout.write(`\r  ${'-'.repeat(Math.round(BAR_WIDTH * pct / 100))}> ${pct}%   `);
    await sleep(90);
  }
  process.stdout.write(`\r  ${'-'.repeat(BAR_WIDTH)}> 100%${note ? '  ' + note : '   '}\n`);
  return result;
}

module.exports = { parse, load, loadLicense, animatedStep, BAR_WIDTH };
