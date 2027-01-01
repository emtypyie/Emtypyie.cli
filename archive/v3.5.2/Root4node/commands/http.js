const fs = require('fs');
const http = require('http');
const https = require('https');

const MAX_REDIRECTS = 5;

// Opens a GET request, follows redirects and resolves with the 200 response stream.
function open(url, { timeout = 10000, headers = {} } = {}, redirects = 0) {
  return new Promise((resolve, reject) => {
    const client = url.startsWith('https:') ? https : http;
    const req = client.get(url, {
      headers: { 'User-Agent': 'emtypyie-cli', ...headers },
      timeout
    }, (res) => {
      const { statusCode } = res;
      if (statusCode >= 300 && statusCode < 400 && res.headers.location) {
        res.resume();
        if (redirects >= MAX_REDIRECTS) return reject(new Error('too many redirects'));
        const next = new URL(res.headers.location, url).href;
        return open(next, { timeout, headers }, redirects + 1).then(resolve, reject);
      }
      if (statusCode !== 200) {
        res.resume();
        const err = new Error(`HTTP ${statusCode}`);
        err.statusCode = statusCode;
        return reject(err);
      }
      resolve(res);
    });
    req.on('timeout', () => req.destroy(new Error('timeout')));
    req.on('error', reject);
  });
}

async function getText(url, options) {
  const res = await open(url, options);
  res.setEncoding('utf8');
  let data = '';
  for await (const chunk of res) data += chunk;
  return data;
}

async function getJson(url, options) {
  return JSON.parse(await getText(url, options));
}

// Streams url to dest. onProgress(downloadedBytes, totalBytes) - total is NaN when unknown.
async function downloadFile(url, dest, onProgress) {
  const res = await open(url, { timeout: 30000 });
  const total = parseInt(res.headers['content-length'], 10);
  let downloaded = 0;
  try {
    await new Promise((resolve, reject) => {
      const file = fs.createWriteStream(dest);
      res.on('data', (chunk) => {
        downloaded += chunk.length;
        if (onProgress) onProgress(downloaded, total);
      });
      res.on('error', reject);
      res.on('aborted', () => reject(new Error('connection closed early')));
      file.on('error', reject);
      file.on('close', resolve);
      res.pipe(file);
    });
  } catch (err) {
    fs.rmSync(dest, { force: true });
    throw err;
  }
  return dest;
}

module.exports = { getText, getJson, downloadFile };
