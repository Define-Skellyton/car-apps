// Cuts the endless MP4 of Chrome's recorder into the short files of a live HLS stream.
//
// Chrome writes "ftyp moov", then a pair "moof mdat" for about every second, each beginning with a
// complete picture (a key frame).

const SEGMENT_SECONDS = 1.9; // two pairs
const KEPT_SEGMENTS = 90; // three minutes, for a car that has lost its signal for a while
const SEGMENTS_TO_START = 2;

/** The boxes in some bytes: [type, start of the content, end] */
const boxesIn = function* (bytes, from = 0, end = bytes.length) {
  while (from + 8 <= end) {
    let size = bytes.readUInt32BE(from);
    let header = 8;
    if (size === 1 && from + 16 <= end) {
      size = Number(bytes.readBigUInt64BE(from + 8));
      header = 16;
    }
    if (size < header || from + size > end) return;
    yield [bytes.toString('latin1', from + 4, from + 8), from + header, from + size];
    from += size;
  }
};

const findBox = (bytes, path, from, end) => {
  const [name, ...rest] = path;
  for (const [type, start, stop] of boxesIn(bytes, from, end)) {
    if (type === name) return rest.length ? findBox(bytes, rest, start, stop) : start;
  }
  return -1;
};

export class LiveStream {
  segments = []; // { number, duration, bytes }
  init = null;
  #rest = Buffer.alloc(0);
  #head = [];
  #open = null; // the segment that still grows: { from, parts }
  #timescale = 0;
  #next = 0;

  constructor(id) {
    this.id = id;
  }

  get isReady() {
    return this.segments.length >= SEGMENTS_TO_START;
  }

  /** The next bytes of the recorder */
  add(chunk) {
    this.#rest = Buffer.concat([this.#rest, chunk]);
    let used = 0;
    for (const [type, start, end] of boxesIn(this.#rest)) {
      this.#addBox(type, this.#rest.subarray(used, end), start - used);
      used = end;
    }
    this.#rest = Buffer.from(this.#rest.subarray(used));
  }

  #addBox(type, box, content) {
    if (type === 'moof') this.#beginFragment(box, content);
    if (type === 'moof' || type === 'mdat') {
      this.#open?.parts.push(Buffer.from(box));
    } else if (!this.init) {
      this.#head.push(Buffer.from(box));
      if (type === 'moov') this.#readHeader(box, content);
    }
  }

  #readHeader(box, content) {
    const at = findBox(box, ['trak', 'mdia', 'mdhd'], content, box.length);
    if (at < 0) throw new Error('The recording has no time scale');
    this.#timescale = box.readUInt32BE(at + (box[at] === 1 ? 20 : 12));
    this.init = Buffer.concat(this.#head);
  }

  #beginFragment(box, content) {
    const at = findBox(box, ['traf', 'tfdt'], content, box.length);
    if (at < 0) return;
    const ticks = box[at] === 1 ? Number(box.readBigUInt64BE(at + 4)) : box.readUInt32BE(at + 4);
    const time = ticks / this.#timescale;
    const duration = this.#open ? time - this.#open.from : 0;
    if (this.#open && duration < SEGMENT_SECONDS) return;
    if (this.#open) {
      this.segments.push({ number: this.#next++, duration, bytes: Buffer.concat(this.#open.parts) });
      if (this.segments.length > KEPT_SEGMENTS) this.segments.shift();
    }
    this.#open = { from: time, parts: [] };
  }

  get playlist() {
    const longest = Math.max(2, ...this.segments.map(({ duration }) => Math.round(duration)));
    return [
      '#EXTM3U',
      '#EXT-X-VERSION:7',
      `#EXT-X-TARGETDURATION:${longest}`,
      `#EXT-X-MEDIA-SEQUENCE:${this.segments[0]?.number ?? 0}`,
      '#EXT-X-MAP:URI="init.mp4"',
      ...this.segments.flatMap(({ number, duration }) => [`#EXTINF:${duration.toFixed(3)},`, `${number}.m4s`]),
      '',
    ].join('\n');
  }

  /** One of the files of the stream: { type, body }, or null */
  file(name) {
    if (name === 'index.m3u8') return { type: 'application/vnd.apple.mpegurl', body: Buffer.from(this.playlist) };
    if (name === 'init.mp4') return this.init && { type: 'video/mp4', body: this.init };
    const number = /^(\d+)\.m4s$/.exec(name)?.[1];
    const segment = number && this.segments.find(segment => segment.number === +number);
    return segment ? { type: 'video/mp4', body: segment.bytes } : null;
  }
}
