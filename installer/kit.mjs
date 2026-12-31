import { readFileSync, readdirSync, statSync } from "node:fs";
import { createHash } from "node:crypto";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { writeZip, newEntry, concat, DEFLATED } from "./zip.mjs";

export const MOD = fileURLToPath(new URL("./kit/libs", import.meta.url));
export function checkMod(dir, version) {
    const lib = readFileSync(join(dir, "libh3coop.so"), "latin1");
    if (!lib.includes(version + "\0")) return `libh3coop.so isn't ${version} (the source's version): build it first`;
    if (!lib.includes("public version: only")) return "libh3coop.so is our testing version (h3coop.cfg counts): build it with PUBLIC=1";
    return null;
}

export const KIT_FILES = ["setup.bat", "setup.py", "patch_apk.py", "apk_sign.py", "README.txt"];
export const KIT_DIRS = ["libs", "signing", "python", "presence"];
const PRIVATE = /\.(apk|hdog|idsig|jks|pk8|pem|pyc)$/i; // never a game file or somebody's own key

export function kitPaths(repo) {
    const walk = (d) => readdirSync(join(repo, d)).sort().flatMap((f) => {
        const rel = `${d}/${f}`;
        if (statSync(join(repo, rel)).isDirectory()) return f === "__pycache__" ? [] : walk(rel);
        return PRIVATE.test(f) ? [] : [rel];
    });
    return [...KIT_FILES, ...KIT_DIRS.flatMap(walk)];
}
const crlf = (b) => Buffer.from(b.toString("utf8").replace(/\r?\n/g, "\r\n"));

export async function makeKit(repo, mod = MOD) {
    const items = [];
    const add = async (name, bytes) => items.push(await newEntry(`H3Coop/${name}`, new Uint8Array(bytes), DEFLATED));
    for (const p of kitPaths(repo)) {
        const b = readFileSync(p.startsWith("libs/") ? join(mod, p.slice(5)) : join(repo, p));
        await add(p, /\.bat$|README\.txt$/.test(p) ? crlf(b) : b);
    }
    for (const f of ["LICENSE", "WHERE-FROM.txt"]) await add(`licenses/libjuice/${f}`, readFileSync(join(repo, "../../source/third_party/libjuice", f)));
    const { parts, length } = writeZip(items);
    const zip = concat(parts, length);
    return { zip, sha256: createHash("sha256").update(zip).digest("hex"), names: items.map((i) => i.name) };
}
