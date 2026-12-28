#!/usr/bin/env node
// Tube, the part for the computer at home. README.md says how to set it up.
//
//   node start.mjs            plays YouTube in a Chrome window and sends it to the car
//   node start.mjs --sign-in  opens that Chrome once in the ordinary way, to sign in to YouTube
import { execFile, spawn } from 'node:child_process';
import { createHash, randomBytes, randomInt, timingSafeEqual } from 'node:crypto';
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { homedir } from 'node:os';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { Chrome, findChrome } from './chrome.mjs';
import { Remote } from './remote.mjs';

const PORT = Number(process.env.TUBE_PORT || 8765);
const FOLDER = process.env.TUBE_FOLDER || join(homedir(), '.tube-for-the-car');
const PROFILE = join(FOLDER, 'chrome');
const LARGEST_ORDER = 10_000; // bytes
const LARGEST_PIECE = 50_000_000;

const here = name => fileURLToPath(new URL(name, import.meta.url));

/* ---- the code ---- */

/** Twelve letters and digits, without those that look alike. It is made once and kept. */
function readCode() {
  const file = join(FOLDER, 'code.txt');
  if (!existsSync(file)) {
    const signs = 'abcdefghjkmnpqrstuvwxyz23456789';
    const code = Array.from({ length: 12 }, () => signs[randomInt(signs.length)]).join('');
    writeFileSync(file, code + '\n', { mode: 0o600 });
  }
  return readFileSync(file, 'utf8').trim();
}

const plain = code => String(code || '').toLowerCase().replace(/[^a-z0-9]/g, '');
const digest = text => createHash('sha256').update(text).digest();

/* ---- the server ---- */

async function readBody(request, limit) {
  const parts = [];
  let size = 0;
  for await (const part of request) {
    size += part.length;
    if (size > limit) throw new Error('too large');
    parts.push(part);
  }
  return Buffer.concat(parts);
}

async function run() {
  const code = readCode();
  const expected = digest(plain(code));
  const cameraPath = '/camera/' + randomBytes(16).toString('hex');
  const cameraPage = readFileSync(here('capture.html'));
  const carPage = readFileSync(here('../web/tube.html'));
  let remote = null;

  const isAllowed = request => timingSafeEqual(digest(plain(request.headers['x-tube-code'])), expected);

  const answer = async (request, response) => {
    const { pathname, searchParams } = new URL(request.url, 'http://localhost');
    const send = (status, type, body = '', headers = {}) => {
      response.writeHead(status, {
        'content-type': type,
        'content-length': Buffer.byteLength(body),
        'cache-control': 'no-store',
        'access-control-allow-origin': '*',
        'access-control-allow-headers': 'x-tube-code, content-type',
        'access-control-expose-headers': 'x-tube-picture',
        ...headers,
      });
      response.end(request.method === 'HEAD' ? undefined : body);
    };
    const sendJson = (value, status = 200) => send(status, 'application/json', JSON.stringify(value));

    if (request.method === 'OPTIONS') return send(204, 'text/plain');
    if (pathname === '/') return send(200, 'text/html; charset=utf-8', carPage);

    // Only our own Chrome knows this path.
    if (pathname === cameraPath) return send(200, 'text/html; charset=utf-8', cameraPage);
    if (pathname.startsWith(cameraPath + '/') && request.method === 'POST') {
      remote?.receive(pathname.slice(cameraPath.length + 1), await readBody(request, LARGEST_PIECE));
      return send(204, 'text/plain');
    }

    const [, folder, stream, name] = pathname.split('/');
    if (folder === 'live') {
      const file = remote?.stream?.id === stream ? remote.stream.file(name) : null;
      if (!file) return send(404, 'text/plain');
      remote.touch();
      return send(200, file.type, file.body);
    }

    if (folder !== 'api') return send(404, 'text/plain');
    if (!isAllowed(request)) {
      await new Promise(resolve => setTimeout(resolve, 1000));
      return sendJson({ error: 'code' }, 403);
    }
    if (!remote) return sendJson({ error: 'starting' }, 503);
    remote.touch();
    if (pathname === '/api/state') return sendJson(remote.state);
    if (pathname === '/api/picture') {
      const picture = await remote.picture(searchParams.get('width'), searchParams.get('height'));
      if (!picture || picture.hash === searchParams.get('have')) return send(204, 'text/plain');
      return send(200, 'image/jpeg', picture.image, { 'x-tube-picture': picture.hash });
    }
    if (request.method !== 'POST') return send(404, 'text/plain');
    const details = JSON.parse((await readBody(request, LARGEST_ORDER)).toString() || '{}');
    const isKnown = await remote.order(pathname.slice('/api/'.length), details);
    return isKnown ? sendJson(remote.state) : send(404, 'text/plain');
  };

  const server = createServer((request, response) => {
    answer(request, response).catch(error => {
      console.log(`${request.method} ${request.url.split('?')[0]}:`, error.message);
      if (!response.headersSent) response.writeHead(500, { 'access-control-allow-origin': '*' });
      response.end();
    });
  });
  // Only this computer can reach it. Tailscale Funnel, which runs here, too, brings the car's requests.
  await new Promise((resolve, reject) => server.on('error', reject).listen(PORT, '127.0.0.1', resolve)).catch(error => {
    console.error(error.code === 'EADDRINUSE' ? 'Tube is running already.' : error.message);
    process.exit(1);
  });

  const cameraAddress = `http://127.0.0.1:${PORT}${cameraPath}`;
  const chrome = new Chrome(PROFILE, cameraAddress);
  chrome.closed.then(() => {
    console.log('Chrome was closed, so Tube ends. If it ended at once, it may still be open from --sign-in.');
    process.exit();
  });
  for (const signal of ['SIGINT', 'SIGTERM']) {
    process.on(signal, () => chrome.process.kill());
  }
  // A Mac would fall asleep.
  if (process.platform === 'darwin') spawn('caffeinate', ['-i', '-w', String(process.pid)], { stdio: 'ignore' });

  const camera = await chrome.findPage(cameraAddress);
  const page = await chrome.openPage(Remote.start);
  const starting = new Remote(page, camera);
  await starting.begin();
  remote = starting;

  const address = await findAddress();
  console.log(`
Tube is ready. Leave this window and both Chrome windows open.

  In the car, type
    Address  ${address || '(Tailscale is not running here: see README.md)'}
    Code     ${code.replace(/(.{4})(?=.)/g, '$1-')}

  The car gets through only while this is switched on:
    tailscale funnel --bg ${PORT}
  and no longer after:
    tailscale funnel reset
`);
}

/* ---- Tailscale ---- */

/** The name of this computer on the internet, such as "mac.tail1234.ts.net", or "" */
async function findAddress() {
  const programs = [
    'tailscale',
    '/Applications/Tailscale.app/Contents/MacOS/Tailscale',
    'C:\\Program Files\\Tailscale\\tailscale.exe',
  ];
  for (const program of programs) {
    const text = await new Promise(resolve => {
      execFile(program, ['status', '--json'], { timeout: 5000 }, (error, output) => resolve(error ? '' : output));
    });
    try {
      const name = JSON.parse(text).Self?.DNSName;
      if (name) return name.replace(/\.$/, '');
    } catch {
      // not this one
    }
  }
  return '';
}

/* ---- start ---- */

if (Number(process.versions.node.split('.')[0]) < 20) {
  console.error('Tube needs Node.js 20 or newer: https://nodejs.org');
  process.exit(1);
}
if (!findChrome()) {
  console.error('Google Chrome was not found. Install it: https://www.google.com/chrome/');
  process.exit(1);
}
mkdirSync(PROFILE, { recursive: true, mode: 0o700 });

if (process.argv.includes('--sign-in')) {
  console.log('Sign in to YouTube in the Chrome window. Then quit that Chrome, and run: node start.mjs');
  spawn(findChrome(), ['--no-first-run', '--no-default-browser-check', '--user-data-dir=' + PROFILE, Remote.start], {
    stdio: 'ignore',
  }).on('exit', () => process.exit());
} else {
  await run();
}
