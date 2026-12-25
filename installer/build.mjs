// The two installers, into installer/out/
import { execFileSync } from "node:child_process";
import { copyFileSync, existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { createHash } from "node:crypto";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { makeKit, checkMod, MOD } from "./kit.mjs";
import { writeZip, newEntry, concat, DEFLATED } from "./zip.mjs";
import { readdirSync } from "node:fs";

const HERE = dirname(fileURLToPath(import.meta.url)), SITE = HERE, REPO = join(HERE, ".."), KIT = join(HERE, "kit"), OUT = join(HERE, "out"), W = join(OUT, "work");
const LIBS = MOD, TEST = process.argv.includes("test");
const CSC = join(process.env.WINDIR || "C:\\Windows", "Microsoft.NET\\Framework64\\v4.0.30319\\csc.exe");
if (!existsSync(CSC)) { console.error("the C# compiler of Windows isn't there: " + CSC); process.exit(1); }
rmSync(OUT, { recursive: true, force: true });
mkdirSync(W, { recursive: true });

const version = readFileSync(join(REPO, "source/src/h3coop.cpp"), "utf8").match(/#define H3COOP_VERSION "([^"]+)"/)[1];
const wrong = checkMod(MOD, version);
if (wrong) { console.error(wrong); process.exit(1); }

const kit = await makeKit(KIT);
writeFileSync(join(W, "kit.zip"), kit.zip);
writeFileSync(join(W, "version.txt"), version);
writeFileSync(join(W, "builds.txt"), JSON.parse(readFileSync(join(SITE, "game-builds.json"), "utf8")).versionCodes.join(" "));
for (const [from, to] of [["pk8", "key.pk8"], ["cert.der", "key.cert"], ["spki.der", "key.spki"]]) {
    const here = join(SITE, "headset-key", "h3coop-headset." + from);
    if (existsSync(here)) { copyFileSync(here, join(W, to)); continue; }
    const r = await fetch("https://h3coop.pages.dev/key/h3coop-headset." + from);
    if (!r.ok) { console.error("the headset key couldn't be downloaded: " + r.status); process.exit(1); }
    writeFileSync(join(W, to), Buffer.from(await r.arrayBuffer()));
}

const csc = (out, args, files) => {
    try { execFileSync(CSC, ["/nologo", "/optimize+", "/platform:x64", "/warn:4", "/warnaserror+", "/nowarn:1607,649", "/utf8output", "/out:" + join(OUT, out), "/r:System.IO.Compression.dll", "/r:System.IO.Compression.FileSystem.dll", "/r:System.Management.dll", ...args, ...files.map((f) => join(HERE, f))], { stdio: "pipe" }); }
    catch (e) { console.error(`${out} doesn't compile:\n${e.stdout}`); process.exit(1); }
};
csc("work/icon.exe", ["/target:exe", "/main:H3Coop.IconMaker"], ["icon.cs", "window.cs"]);
execFileSync(join(W, "icon.exe"), [join(W, "h3coop.ico")]);

const about = (title, file) => {
    writeFileSync(join(W, file), `using System.Reflection;\n[assembly: AssemblyTitle("${title}")]\n[assembly: AssemblyDescription("${title}")]\n[assembly: AssemblyVersion("${version}.0")]\n[assembly: AssemblyFileVersion("${version}.0")]\n[assembly: AssemblyInformationalVersion("${version}")]\n`);
    return "out/work/" + file;
};
const res = (...names) => names.map((n) => `/res:${join(W, n)},${n}`);
copyFileSync(join(LIBS, "libh3coop.so"), join(W, "libh3coop.so"));
copyFileSync(join(LIBS, "libmain-headset.so"), join(W, "libmain.so")); // (the PC one is in the kit)
const look = ["/win32manifest:" + join(HERE, "app.manifest"), "/win32icon:" + join(W, "h3coop.ico")];
const PC = res("kit.zip", "version.txt"), QUEST = res("libmain.so", "libh3coop.so", "version.txt", "builds.txt", "key.pk8", "key.cert", "key.spki");
csc("H3Coop-PC-Setup.exe", ["/target:winexe", ...look, ...PC], ["window.cs", "pc.cs", about("H3Coop for PC", "pc-about.cs")]);
csc("H3Coop-Quest-Setup.exe", ["/target:winexe", ...look, ...QUEST], ["window.cs", "apk.cs", "quest.cs", about("H3Coop for Quest", "quest-about.cs")]);
if (TEST) {
    csc("work/flow.exe", ["/target:exe", "/define:TEST", ...PC, ...QUEST.filter((r) => !PC.includes(r))], ["window.cs", "pc.cs", "apk.cs", "quest.cs", "test/flow.cs"]);
    // a kit whose setup.py finds no game until it's told the right folder (the real one would look on all drives, and find ours)
    const stub = `import os, sys\nd = os.environ.get("H3COOP_GAMES", "")\nprint("Looking for H3VR2 on all drives (a few seconds)...")\nif d.endswith("right"):\n    print("Your game: here")\n    sys.exit(0)\nif d.endswith("running"):\n    print("H3VR2 is running. Quit the game, then try again.")\n    sys.exit(1)\nprint("@need games")\nprint("not for the window")\nsys.exit(1)\n`;
    const items = [await newEntry("H3Coop/setup.py", new TextEncoder().encode(stub), DEFLATED)];
    for (const f of readdirSync(join(KIT, "python"))) items.push(await newEntry("H3Coop/python/" + f, new Uint8Array(readFileSync(join(KIT, "python", f))), DEFLATED));
    const z = writeZip(items);
    writeFileSync(join(W, "stub.zip"), concat(z.parts, z.length));
    csc("work/need.exe", ["/target:exe", "/define:TEST", "/res:" + join(W, "stub.zip") + ",kit.zip", ...res("version.txt"), ...QUEST.filter((r) => !PC.includes(r))], ["window.cs", "pc.cs", "apk.cs", "quest.cs", "test/flow.cs"]);
    csc("work/adb.exe", ["/target:exe"], ["test/fakeadb.cs"]);
}
for (const f of ["H3Coop-PC-Setup.exe", "H3Coop-Quest-Setup.exe"]) {
    const b = readFileSync(join(OUT, f));
    console.log(`${f}: ${(b.length / 1048576).toFixed(1)} MB, sha256 ${createHash("sha256").update(b).digest("hex")}`);
}
console.log(`H3Coop ${version}, public version`);
