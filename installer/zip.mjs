// Reading and writing the APK's zip, without unpacking or packing the game's files again

const SIG_LOCAL = 0x04034b50, SIG_CENTRAL = 0x02014b50, SIG_END = 0x06054b50;

export const STORED = 0, DEFLATED = 8;

// ==== CRC-32 (what every zip entry carries) ====
const CRC_TABLE = (() => {
    const t = new Uint32Array(256);
    for (let n = 0; n < 256; n++) {
        let c = n;
        for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
        t[n] = c >>> 0;
    }
    return t;
})();
export function crc32(bytes) {
    let c = 0xffffffff;
    for (let i = 0; i < bytes.length; i++) c = CRC_TABLE[(c ^ bytes[i]) & 0xff] ^ (c >>> 8);
    return (c ^ 0xffffffff) >>> 0;
}

async function deflateRaw(bytes) {
    const s = new Blob([bytes]).stream().pipeThrough(new CompressionStream("deflate-raw"));
    return new Uint8Array(await new Response(s).arrayBuffer());
}
async function inflateRaw(bytes) {
    const s = new Blob([bytes]).stream().pipeThrough(new DecompressionStream("deflate-raw"));
    return new Uint8Array(await new Response(s).arrayBuffer());
}

// ==== reading ====
export function readZip(buf) {
    const dv = new DataView(buf.buffer, buf.byteOffset, buf.byteLength);
    let end = -1;
    for (let i = buf.length - 22; i >= Math.max(0, buf.length - 22 - 65535); i--) {
        if (dv.getUint32(i, true) === SIG_END) { end = i; break; }
    }
    if (end < 0) throw new Error("not a zip file (no end record)");
    const count = dv.getUint16(end + 10, true);
    const cdSize = dv.getUint32(end + 12, true);
    const cdOffset = dv.getUint32(end + 16, true);
    if (count === 0xffff || cdOffset === 0xffffffff) throw new Error("zip64 isn't supported");
    const dec = new TextDecoder();
    const entries = [];
    let p = cdOffset;
    for (let k = 0; k < count; k++) {
        if (dv.getUint32(p, true) !== SIG_CENTRAL) throw new Error("broken central directory");
        const e = {
            madeBy: dv.getUint16(p + 4, true),
            needed: dv.getUint16(p + 6, true),
            flags: dv.getUint16(p + 8, true),
            method: dv.getUint16(p + 10, true),
            time: dv.getUint16(p + 12, true),
            date: dv.getUint16(p + 14, true),
            crc: dv.getUint32(p + 16, true),
            csize: dv.getUint32(p + 20, true),
            usize: dv.getUint32(p + 24, true),
            intAttr: dv.getUint16(p + 36, true),
            extAttr: dv.getUint32(p + 38, true),
        };
        const nlen = dv.getUint16(p + 28, true), xlen = dv.getUint16(p + 30, true), clen = dv.getUint16(p + 32, true);
        const local = dv.getUint32(p + 42, true);
        e.name = dec.decode(buf.subarray(p + 46, p + 46 + nlen));
        if (dv.getUint32(local, true) !== SIG_LOCAL) throw new Error("broken entry: " + e.name);
        const start = local + 30 + dv.getUint16(local + 26, true) + dv.getUint16(local + 28, true);
        e.dataOffset = start;
        e.raw = () => buf.subarray(start, start + e.csize);
        e.bytes = async () => {
            const r = e.raw();
            if (e.method === STORED) return r;
            if (e.method === DEFLATED) return inflateRaw(r);
            throw new Error(`entry ${e.name}: compression ${e.method} isn't supported`);
        };
        entries.push(e);
        p += 46 + nlen + xlen + clen;
    }
    // An APK Signing Block, if there is one, ends right where the central directory starts
    let sigBlock = null;
    if (cdOffset >= 32) {
        const magic = dec.decode(buf.subarray(cdOffset - 16, cdOffset));
        if (magic === "APK Sig Block 42") {
            const size = Number(dv.getBigUint64(cdOffset - 24, true));
            const startBlock = cdOffset - size - 8;
            if (startBlock >= 0) sigBlock = { start: startBlock, end: cdOffset, bytes: buf.subarray(startBlock, cdOffset) };
        }
    }
    return { entries, cdOffset, cdSize, endOffset: end, sigBlock, buf };
}

// ==== writing ====
export function writeZip(items) {
    const enc = new TextEncoder();
    const parts = [];
    const central = [];
    let off = 0;
    for (const it of items) {
        const name = enc.encode(it.name);
        let extra = new Uint8Array(0);
        if (it.method === STORED) {
            const align = it.name.endsWith(".so") ? 16384 : 4;
            let pad = (align - ((off + 30 + name.length) % align)) % align;
            if (pad && pad < 4) pad += align; // an extra field needs 4 bytes at least
            if (pad) {
                extra = new Uint8Array(pad);
                const x = new DataView(extra.buffer);
                x.setUint16(0, 0xd935, true); // the id zipalign uses for padding
                x.setUint16(2, pad - 4, true);
            }
        }
        const flags = (it.flags || 0) & 0x0800; // keep "UTF-8 name"; never a data descriptor
        const h = new Uint8Array(30);
        const d = new DataView(h.buffer);
        d.setUint32(0, SIG_LOCAL, true);
        d.setUint16(4, it.needed || 20, true);
        d.setUint16(6, flags, true);
        d.setUint16(8, it.method, true);
        d.setUint16(10, it.time || 0, true);
        d.setUint16(12, it.date || 0x21, true);
        d.setUint32(14, it.crc >>> 0, true);
        d.setUint32(18, it.csize >>> 0, true);
        d.setUint32(22, it.usize >>> 0, true);
        d.setUint16(26, name.length, true);
        d.setUint16(28, extra.length, true);
        central.push({ it, name, flags, off });
        parts.push(h, name, extra, it.data);
        off += 30 + name.length + extra.length + it.data.length;
        if (off > 0xffffffff) throw new Error("too big for a zip without zip64");
    }
    const cdOffset = off;
    for (const { it, name, flags, off: lo } of central) {
        const h = new Uint8Array(46);
        const d = new DataView(h.buffer);
        d.setUint32(0, SIG_CENTRAL, true);
        d.setUint16(4, it.madeBy || 20, true);
        d.setUint16(6, it.needed || 20, true);
        d.setUint16(8, flags, true);
        d.setUint16(10, it.method, true);
        d.setUint16(12, it.time || 0, true);
        d.setUint16(14, it.date || 0x21, true);
        d.setUint32(16, it.crc >>> 0, true);
        d.setUint32(20, it.csize >>> 0, true);
        d.setUint32(24, it.usize >>> 0, true);
        d.setUint16(28, name.length, true);
        d.setUint16(36, it.intAttr || 0, true);
        d.setUint32(38, it.extAttr || 0, true);
        d.setUint32(42, lo, true);
        parts.push(h, name);
        off += 46 + name.length;
    }
    const cdLength = off - cdOffset;
    const e = new Uint8Array(22);
    const d = new DataView(e.buffer);
    d.setUint32(0, SIG_END, true);
    d.setUint16(8, items.length, true);
    d.setUint16(10, items.length, true);
    d.setUint32(12, cdLength, true);
    d.setUint32(16, cdOffset, true);
    parts.push(e);
    off += 22;
    return { parts, length: off, cdOffset, cdLength };
}

// An entry read from a zip, to be written again as it is (compressed bytes copied, not repacked)
export function copyOf(e, newName) {
    return {
        name: newName || e.name, method: e.method, crc: e.crc, csize: e.csize, usize: e.usize, data: e.raw(),
        time: e.time, date: e.date, extAttr: e.extAttr, intAttr: e.intAttr, flags: e.flags, madeBy: e.madeBy, needed: e.needed,
    };
}

// A new entry from its content, stored or deflated
export async function newEntry(name, content, method, like) {
    const data = method === DEFLATED ? await deflateRaw(content) : content;
    return {
        name, method, crc: crc32(content), csize: data.length, usize: content.length, data,
        time: like?.time || 0, date: like?.date || 0x21, extAttr: like?.extAttr || 0, intAttr: 0, flags: 0,
        madeBy: like?.madeBy || 20, needed: 20,
    };
}

export function concat(parts, length) {
    const out = new Uint8Array(length ?? parts.reduce((n, p) => n + p.length, 0));
    let o = 0;
    for (const p of parts) { out.set(p, o); o += p.length; }
    return out;
}
