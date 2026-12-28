// The YouTube window as the car uses it. It has two modes:
//   browse  the car shows still pictures of the page and sends taps back
//   watch   a video fills the window, and the car gets it as a live stream
import { createHash, randomBytes } from 'node:crypto';
import { CAPTURE_TITLE } from './chrome.mjs';
import { LiveStream } from './stream.mjs';

const START = process.env.TUBE_START || 'https://www.youtube.com/';
const WATCH_SIZE = { width: 854, height: 480 };
const VIDEO_BITS = Number(process.env.TUBE_VIDEO_KBPS || 1500) * 1000;
const LOOK_EVERY_MS = 400;
const AWAY_AFTER_MS = 3 * 60 * 1000; // so long without a word from the car, and the video stops

const wait = ms => new Promise(resolve => setTimeout(resolve, ms));
const clamp = (value, least, most) => Math.min(most, Math.max(least, Number(value) || 0));
const isVideoPage = url => /^\/(watch|shorts\/|live\/)/.test(new URL(url).pathname);

export class Remote {
  mode = 'browse';
  title = '';
  paused = false; // by the car
  problem = '';
  stream = null;
  #size = { width: 748, height: 600 };
  #seenAt = Date.now();
  #order = Promise.resolve();

  constructor(page, camera) {
    this.page = page; // the YouTube tab
    this.camera = camera; // capture.html
  }

  static get start() {
    return START;
  }

  async begin() {
    await this.#setSize(this.#size);
    this.#watchAddress();
  }

  /** The car has asked for something. */
  touch() {
    this.#seenAt = Date.now();
  }

  get state() {
    const { mode, title, paused, problem } = this;
    return { mode, title, paused, problem, stream: this.stream?.isReady ? this.stream.id : null };
  }

  /** Orders are carried out one after the other. */
  #queue(work) {
    const result = this.#order.then(work);
    this.#order = result.catch(() => {});
    return result;
  }

  #setSize({ width, height }) {
    return this.page.send('Emulation.setDeviceMetricsOverride', { width, height, deviceScaleFactor: 1, mobile: false });
  }

  /* ---- what goes on in the window ---- */

  async #watchAddress() {
    for (;;) {
      await wait(LOOK_EVERY_MS);
      try {
        const { url, title } = await this.page.evaluate('({ url: location.href, title: document.title })');
        if (title !== CAPTURE_TITLE) this.title = title.replace(/^\(\d+\) /, '').replace(/ - YouTube$/, '');
        const isAway = Date.now() - this.#seenAt > AWAY_AFTER_MS;
        if (this.mode === 'watch' && (isAway || !isVideoPage(url))) await this.#queue(() => this.#stopWatching());
        else if (this.mode === 'browse' && !isAway && isVideoPage(url)) await this.#queue(() => this.#startWatching());
      } catch (error) {
        if (this.page.chrome.process.exitCode !== null) return;
        // Between two pages there is nothing to ask. The next look will tell.
        if (this.mode === 'watch' && !this.stream) this.problem = error.message;
      }
    }
  }

  async #startWatching() {
    this.mode = 'watch';
    this.paused = false;
    this.problem = '';
    this.stream = null;
    try {
      await this.#setSize(WATCH_SIZE);
      await this.page.evaluate(`(async () => {
        for (let i = 0; i < 75 && !document.querySelector('video')?.readyState; i++) {
          await new Promise(resolve => setTimeout(resolve, 200));
        }
        const video = document.querySelector('video');
        if (!video) throw new Error('There is no video on this page');
        video.pause();
        if (!document.fullscreenElement) {
          await (video.closest('#movie_player') || video.parentElement).requestFullscreen();
        }
      })()`);
      await this.#openCamera();
      await this.#record();
      await this.#video('video.play()');
    } catch (error) {
      this.problem = error.message;
      console.log('The video could not be sent to the car:', error.message);
    }
  }

  async #openCamera() {
    const { width, height } = WATCH_SIZE;
    // Chrome looks for the tab to film by its title.
    await this.page.evaluate(`window.tubeTitle = document.title; document.title = '${CAPTURE_TITLE}'`);
    try {
      await this.camera.send('Page.bringToFront');
      await this.camera.evaluate(`openSource(${width}, ${height})`);
    } finally {
      await this.page.evaluate('document.title = window.tubeTitle');
    }
  }

  /** Begins a new stream. Nobody can guess its name, so the name is the key to it. */
  async #record() {
    const { width, height } = WATCH_SIZE;
    this.stream = new LiveStream(randomBytes(16).toString('hex'));
    await this.camera.evaluate(`startRecorder('${this.stream.id}', ${width}, ${height}, ${VIDEO_BITS})`);
  }

  async #stopWatching() {
    this.mode = 'browse';
    this.stream = null;
    this.problem = '';
    await this.camera.evaluate('stopRecorder()');
    await this.#video('video.pause()');
    await this.page.evaluate('document.fullscreenElement && document.exitFullscreen()');
    await this.#setSize(this.#size);
    await this.#leaveVideoPage();
  }

  /** Back to the page from which the first video was opened */
  async #leaveVideoPage() {
    const { currentIndex, entries } = await this.page.send('Page.getNavigationHistory');
    if (!isVideoPage(entries[currentIndex].url)) return;
    const before = entries.slice(0, currentIndex).reverse();
    const entry = before.find(({ url }) => url.startsWith('http') && !isVideoPage(url));
    if (entry) await this.page.send('Page.navigateToHistoryEntry', { entryId: entry.id });
    else await this.page.send('Page.navigate', { url: START });
    for (let i = 0; i < 25; i++) {
      await wait(200);
      const url = await this.page.evaluate('location.href').catch(() => null);
      if (url && !isVideoPage(url)) return;
    }
  }

  #video(code) {
    return this.page.evaluate(`{
      const video = document.querySelector('.html5-main-video') || document.querySelector('video');
      if (video) { ${code} }
    }`);
  }

  /** The next bytes of the recorder */
  receive(streamId, bytes) {
    if (this.stream?.id === streamId) this.stream.add(bytes);
  }

  /* ---- what the car can ask for ---- */

  /** The page as it looks now: { hash, image } */
  async picture(width, height) {
    const size = { width: Math.round(clamp(width, 320, 1280)), height: Math.round(clamp(height, 200, 1280)) };
    return this.#queue(async () => {
      if (this.mode !== 'browse') return null;
      if (size.width !== this.#size.width || size.height !== this.#size.height) {
        this.#size = size;
        await this.#setSize(size);
        await wait(200);
      }
      const { data } = await this.page.send('Page.captureScreenshot', { format: 'jpeg', quality: 60 });
      const image = Buffer.from(data, 'base64');
      return { image, hash: createHash('sha256').update(image).digest('hex').slice(0, 16) };
    });
  }

  orders = {
    home: () => this.#open(START),
    search: ({ text }) => this.#open(new URL('/results?search_query=' + encodeURIComponent(text || ''), START).href),
    back: () => (this.mode === 'watch' ? this.#stopWatching() : this.page.evaluate('history.back()')),
    scroll: ({ by }) => this.#mouse('mouseWheel', 0.5, 0.5, { deltaX: 0, deltaY: clamp(by, -3, 3) * this.#size.height }),
    /** x and y: 0 at the left and the top, 1 at the right and the bottom */
    tap: async ({ x, y }) => {
      await this.#mouse('mouseMoved', x, y);
      await this.#mouse('mousePressed', x, y, { button: 'left', clickCount: 1 });
      await this.#mouse('mouseReleased', x, y, { button: 'left', clickCount: 1 });
    },
    pause: async () => {
      // The recorder rests, too. So the car can play on later without a gap.
      this.paused = true;
      await this.#video('video.pause()');
      await this.camera.evaluate('pauseRecorder(true)');
    },
    play: async () => {
      this.paused = false;
      await this.camera.evaluate('pauseRecorder(false)');
      await this.#video('video.play()');
    },
    /** A new stream, so that the car does not first play what lies between. */
    skip: async ({ by }) => {
      this.paused = false;
      await this.#video(`video.pause(); video.currentTime += ${clamp(by, -600, 600)}`);
      await this.#record();
      await this.#video('video.play()');
    },
    /** The car has lost the stream. */
    restart: async () => {
      if (this.mode === 'watch') await this.#startWatching();
    },
  };

  async order(name, details) {
    if (!Object.hasOwn(this.orders, name)) return false;
    await this.#queue(() => this.orders[name](details));
    return true;
  }

  async #open(url) {
    if (this.mode === 'watch') await this.#stopWatching();
    await this.page.send('Page.navigate', { url });
  }

  #mouse(type, x, y, more = {}) {
    const { width, height } = this.mode === 'watch' ? WATCH_SIZE : this.#size;
    return this.page.send('Input.dispatchMouseEvent', {
      type,
      x: clamp(x, 0, 1) * width,
      y: clamp(y, 0, 1) * height,
      ...more,
    });
  }
}
