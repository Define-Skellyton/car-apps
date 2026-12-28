// Starts Google Chrome with a profile of its own and gives it orders through a pipe (the DevTools
// protocol). Nothing else on the computer can use that pipe, and the everyday Chrome stays as it is.
import { spawn } from 'node:child_process';
import { existsSync } from 'node:fs';
import { join } from 'node:path';

const env = process.env;

const PLACES = {
  darwin: [
    '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',
    join(env.HOME || '', 'Applications/Google Chrome.app/Contents/MacOS/Google Chrome'),
  ],
  win32: [env.PROGRAMFILES, env['PROGRAMFILES(X86)'], env.LOCALAPPDATA]
    .filter(Boolean)
    .map(folder => join(folder, 'Google\\Chrome\\Application\\chrome.exe')),
  linux: ['/usr/bin/google-chrome', '/usr/bin/google-chrome-stable', '/opt/google/chrome/chrome'],
};

export const findChrome = () => {
  if (env.TUBE_CHROME) return env.TUBE_CHROME;
  return (PLACES[process.platform] || []).find(existsSync);
};

/** The title that the watched tab gets for a moment, so that Chrome shares that tab unasked. */
export const CAPTURE_TITLE = 'tube-for-the-car';

const FLAGS = [
  '--no-first-run',
  '--no-default-browser-check',
  '--remote-debugging-pipe',
  '--auto-select-tab-capture-source-by-title=' + CAPTURE_TITLE,
  '--autoplay-policy=no-user-gesture-required',
  // The window goes on drawing when another one lies over it.
  '--disable-backgrounding-occluded-windows',
  '--disable-renderer-backgrounding',
  '--disable-background-timer-throttling',
  '--window-size=900,960',
];

/** One tab */
class Page {
  constructor(chrome, session, target) {
    this.chrome = chrome;
    this.session = session;
    this.target = target;
  }

  send(method, params) {
    return this.chrome.send(method, params, this.session);
  }

  /** The value of a JavaScript expression. It counts as a tap, which some functions ask for. */
  async evaluate(expression) {
    const { result, exceptionDetails } = await this.send('Runtime.evaluate', {
      expression,
      awaitPromise: true,
      returnByValue: true,
      userGesture: true,
    });
    if (exceptionDetails) {
      throw new Error(exceptionDetails.exception?.description || exceptionDetails.text);
    }
    return result.value;
  }
}

export class Chrome {
  #lastId = 0;
  #pending = new Map();

  constructor(profile, address) {
    const extra = env.TUBE_CHROME_FLAGS ? env.TUBE_CHROME_FLAGS.split(' ') : [];
    this.process = spawn(findChrome(), [...FLAGS, ...extra, '--user-data-dir=' + profile, address], {
      stdio: ['ignore', 'ignore', 'ignore', 'pipe', 'pipe'],
    });
    this.closed = new Promise(resolve => {
      this.process.on('exit', resolve);
      this.process.on('error', resolve);
    });
    this.closed.then(() => {
      for (const { reject } of this.#pending.values()) reject(new Error('Chrome was closed'));
      this.#pending.clear();
    });
    const [, , , orders, answers] = this.process.stdio;
    orders.on('error', () => {});
    this.orders = orders;
    let rest = [];
    answers.on('data', chunk => {
      let from = 0;
      for (let end; (end = chunk.indexOf(0, from)) >= 0; from = end + 1) {
        rest.push(chunk.subarray(from, end));
        this.#receive(JSON.parse(Buffer.concat(rest).toString()));
        rest = [];
      }
      rest.push(chunk.subarray(from));
    });
  }

  #receive({ id, result, error }) {
    const waiting = this.#pending.get(id);
    if (!waiting) return; // an event
    this.#pending.delete(id);
    if (error) waiting.reject(new Error(error.message));
    else waiting.resolve(result);
  }

  send(method, params = {}, sessionId) {
    return new Promise((resolve, reject) => {
      const id = ++this.#lastId;
      const timer = setTimeout(() => {
        this.#pending.delete(id);
        reject(new Error(`${method}: Chrome does not answer`));
      }, 30000);
      const settle = callback => value => {
        clearTimeout(timer);
        callback(value);
      };
      this.#pending.set(id, { resolve: settle(resolve), reject: settle(reject) });
      this.orders.write(JSON.stringify({ id, method, params, sessionId }) + '\0');
    });
  }

  async attach(targetId) {
    const { sessionId } = await this.send('Target.attachToTarget', { targetId, flatten: true });
    return new Page(this, sessionId, targetId);
  }

  /** The tab with that address, as soon as there is one */
  async findPage(address) {
    for (let i = 0; i < 100; i++) {
      const { targetInfos } = await this.send('Target.getTargets');
      const found = targetInfos.find(({ type, url }) => type === 'page' && url === address);
      if (found) return this.attach(found.targetId);
      await new Promise(resolve => setTimeout(resolve, 200));
    }
    throw new Error('Chrome did not open its first page');
  }

  /** A tab in a window of its own: a tab behind another one would not be drawn. */
  async openPage(url) {
    const { targetId } = await this.send('Target.createTarget', { url, newWindow: true });
    return this.attach(targetId);
  }
}
