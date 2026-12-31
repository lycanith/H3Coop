// Puts H3-Linked into the game's APK without unpacking it, and signs it (v2).
using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;

namespace H3Coop
{
    struct Part { public byte[] B; public int At, Len; public Part(byte[] b) { B = b; At = 0; Len = b.Length; } public Part(byte[] b, int at, int len) { B = b; At = at; Len = len; } }

    class Entry
    {
        public string Name;
        public int Method, Flags, Time, Date, IntAttr, MadeBy, Needed;
        public uint Crc, USize, ExtAttr;
        public Part Data;   // as it's in the zip
        public Entry As(string name) { Entry e = (Entry)MemberwiseClone(); e.Name = name; return e; }
        public byte[] Content()
        {
            if (Method == 0) { byte[] r = new byte[Data.Len]; Buffer.BlockCopy(Data.B, Data.At, r, 0, Data.Len); return r; }
            if (Method != 8) throw new Exception("entry " + Name + ": compression " + Method + " isn't supported");
            using (DeflateStream d = new DeflateStream(new MemoryStream(Data.B, Data.At, Data.Len), CompressionMode.Decompress)) using (MemoryStream m = new MemoryStream()) { d.CopyTo(m); return m.ToArray(); }
        }
    }

    class Zip
    {
        public byte[] Buf;
        public List<Entry> Entries = new List<Entry>();
        public int CdAt, CdLen, EndAt, SigAt = -1;   // SigAt: where an APK Signing Block begins

        static int U16(byte[] b, int o) { return b[o] | b[o + 1] << 8; }
        static uint U32(byte[] b, int o) { return BitConverter.ToUInt32(b, o); }

        public static Zip Read(byte[] buf)
        {
            Zip z = new Zip { Buf = buf, EndAt = -1 };
            for (int i = buf.Length - 22; i >= Math.Max(0, buf.Length - 22 - 65535); i--)
                if (U32(buf, i) == 0x06054b50) { z.EndAt = i; break; }
            if (z.EndAt < 0) throw new Exception("not a zip file (no end record)");
            int count = U16(buf, z.EndAt + 10);
            uint cd = U32(buf, z.EndAt + 16);
            if (count == 0xffff || cd == 0xffffffff) throw new Exception("zip64 isn't supported");
            z.CdLen = (int)U32(buf, z.EndAt + 12);
            z.CdAt = checked((int)cd);
            int p = z.CdAt;
            for (int k = 0; k < count; k++)
            {
                if (U32(buf, p) != 0x02014b50) throw new Exception("broken central directory");
                int nlen = U16(buf, p + 28), xlen = U16(buf, p + 30), clen = U16(buf, p + 32), local = checked((int)U32(buf, p + 42));
                Entry e = new Entry { MadeBy = U16(buf, p + 4), Needed = U16(buf, p + 6), Flags = U16(buf, p + 8), Method = U16(buf, p + 10), Time = U16(buf, p + 12), Date = U16(buf, p + 14),
                    Crc = U32(buf, p + 16), USize = U32(buf, p + 24), IntAttr = U16(buf, p + 36), ExtAttr = U32(buf, p + 38), Name = Encoding.UTF8.GetString(buf, p + 46, nlen) };
                if (U32(buf, local) != 0x04034b50) throw new Exception("broken entry: " + e.Name);
                e.Data = new Part(buf, local + 30 + U16(buf, local + 26) + U16(buf, local + 28), checked((int)U32(buf, p + 20)));
                if (e.Data.At + (long)e.Data.Len > buf.Length) throw new Exception("cut off entry: " + e.Name);
                z.Entries.Add(e);
                p += 46 + nlen + xlen + clen;
            }
            if (z.CdAt >= 32 && Encoding.ASCII.GetString(buf, z.CdAt - 16, 16) == "APK Sig Block 42")
            {
                long at = z.CdAt - (long)BitConverter.ToUInt64(buf, z.CdAt - 24) - 8;
                if (at >= 0 && at < z.CdAt) z.SigAt = (int)at;
            }
            return z;
        }
        public Entry Find(string name) { return Entries.Find(delegate(Entry e) { return e.Name == name; }); }

        static readonly uint[] crcs = Table();
        static uint[] Table()
        {
            uint[] t = new uint[256];
            for (uint n = 0; n < 256; n++) { uint c = n; for (int k = 0; k < 8; k++) c = (c & 1) != 0 ? 0xedb88320 ^ (c >> 1) : c >> 1; t[n] = c; }
            return t;
        }
        public static uint Crc32(byte[] b) { uint c = 0xffffffff; foreach (byte x in b) c = crcs[(c ^ x) & 0xff] ^ (c >> 8); return c ^ 0xffffffff; }

        public static Entry New(string name, byte[] content, int method, Entry like)
        {
            byte[] data = content;
            if (method == 8) using (MemoryStream m = new MemoryStream()) { using (DeflateStream d = new DeflateStream(m, CompressionLevel.Optimal, true)) d.Write(content, 0, content.Length); data = m.ToArray(); }
            Entry e = new Entry { Name = name, Method = method, Crc = Crc32(content), USize = (uint)content.Length, Data = new Part(data), Date = 0x21, MadeBy = 20, Needed = 20 };
            if (like != null) { e.Time = like.Time; e.Date = like.Date; e.ExtAttr = like.ExtAttr; e.MadeBy = like.MadeBy; }
            return e;
        }

        // Uncompressed entries begin at a multiple of 4 bytes, libraries at one of 16 KB: the game loads those straight from the APK
        public static List<Part> Write(List<Entry> items, out int cdAt, out int cdLen)
        {
            List<Part> parts = new List<Part>();
            List<byte[]> names = new List<byte[]>();
            List<long> offs = new List<long>();
            long off = 0;
            foreach (Entry it in items)
            {
                byte[] name = Encoding.UTF8.GetBytes(it.Name), extra = new byte[0];
                if (it.Method == 0)
                {
                    int align = it.Name.EndsWith(".so") ? 16384 : 4, pad = (int)((align - (off + 30 + name.Length) % align) % align);
                    if (pad > 0 && pad < 4) pad += align;
                    if (pad > 0) { extra = new byte[pad]; Put16(extra, 0, 0xd935); Put16(extra, 2, pad - 4); }
                }
                byte[] h = new byte[30];
                Put32(h, 0, 0x04034b50); Put16(h, 4, it.Needed == 0 ? 20 : it.Needed); Put16(h, 6, it.Flags & 0x0800); Put16(h, 8, it.Method); Put16(h, 10, it.Time); Put16(h, 12, it.Date == 0 ? 0x21 : it.Date);
                Put32(h, 14, it.Crc); Put32(h, 18, (uint)it.Data.Len); Put32(h, 22, it.USize); Put16(h, 26, name.Length); Put16(h, 28, extra.Length);
                names.Add(name); offs.Add(off);
                parts.Add(new Part(h)); parts.Add(new Part(name)); parts.Add(new Part(extra)); parts.Add(it.Data);
                off += 30 + name.Length + extra.Length + (long)it.Data.Len;
                if (off > int.MaxValue) throw new Exception("the game is too big for this installer");
            }
            cdAt = (int)off;
            for (int i = 0; i < items.Count; i++)
            {
                Entry it = items[i];
                byte[] h = new byte[46];
                Put32(h, 0, 0x02014b50); Put16(h, 4, it.MadeBy == 0 ? 20 : it.MadeBy); Put16(h, 6, it.Needed == 0 ? 20 : it.Needed); Put16(h, 8, it.Flags & 0x0800); Put16(h, 10, it.Method); Put16(h, 12, it.Time); Put16(h, 14, it.Date == 0 ? 0x21 : it.Date);
                Put32(h, 16, it.Crc); Put32(h, 20, (uint)it.Data.Len); Put32(h, 24, it.USize); Put16(h, 28, names[i].Length); Put16(h, 36, it.IntAttr); Put32(h, 38, it.ExtAttr); Put32(h, 42, (uint)offs[i]);
                parts.Add(new Part(h)); parts.Add(new Part(names[i]));
                off += 46 + names[i].Length;
            }
            cdLen = checked((int)off) - cdAt;
            return parts;
        }
        public static byte[] End(int count, int cdLen, uint cdAt)
        {
            byte[] e = new byte[22];
            Put32(e, 0, 0x06054b50); Put16(e, 8, count); Put16(e, 10, count); Put32(e, 12, (uint)cdLen); Put32(e, 16, cdAt);
            return e;
        }
        public static void Put16(byte[] b, int o, int v) { b[o] = (byte)v; b[o + 1] = (byte)(v >> 8); }
        public static void Put32(byte[] b, int o, uint v) { b[o] = (byte)v; b[o + 1] = (byte)(v >> 8); b[o + 2] = (byte)(v >> 16); b[o + 3] = (byte)(v >> 24); }
    }

    class Key
    {
        public byte[] Cert, Spki;
        public RSAParameters Rsa;

        // pk8: PKCS#8, which this .NET can't read by itself: SEQ { 0, SEQ algorithm, OCTETS { SEQ { 0, n, e, d, p, q, dp, dq, iq } } }
        public Key(byte[] pk8, byte[] cert, byte[] spki)
        {
            Cert = cert; Spki = spki;
            int at = 0;
            Der(pk8, ref at, 0x30); Skip(pk8, ref at); Skip(pk8, ref at); Der(pk8, ref at, 0x04); Der(pk8, ref at, 0x30); Skip(pk8, ref at);
            byte[] n = Int(pk8, ref at, 0);
            int half = n.Length / 2;
            Rsa = new RSAParameters { Modulus = n, Exponent = Int(pk8, ref at, 0), D = Int(pk8, ref at, n.Length), P = Int(pk8, ref at, half), Q = Int(pk8, ref at, half), DP = Int(pk8, ref at, half), DQ = Int(pk8, ref at, half), InverseQ = Int(pk8, ref at, half) };
        }
        static int Der(byte[] b, ref int at, int tag)
        {
            if (b[at++] != tag) throw new Exception("the key can't be read");
            int n = b[at++];
            if (n >= 0x80) { int k = n & 0x7f; n = 0; while (k-- > 0) n = n << 8 | b[at++]; }
            return n;
        }
        static void Skip(byte[] b, ref int at) { int n = Der(b, ref at, b[at]); at += n; }
        static byte[] Int(byte[] b, ref int at, int size)
        {
            int n = Der(b, ref at, 2), from = at;
            at += n;
            while (n > 1 && b[from] == 0) { from++; n--; }
            byte[] r = new byte[Math.Max(size, n)];
            Buffer.BlockCopy(b, from, r, r.Length - n, n);
            return r;
        }
        public byte[] Sign(byte[] data) { using (RSACryptoServiceProvider r = Csp(Rsa)) return r.SignData(data, "SHA256"); }
        public static bool Verify(RSAParameters pub, byte[] data, byte[] sig) { using (RSACryptoServiceProvider r = Csp(pub)) return r.VerifyData(data, "SHA256", sig); }
        static RSACryptoServiceProvider Csp(RSAParameters k)
        {
            RSACryptoServiceProvider r = new RSACryptoServiceProvider(new CspParameters(24));   // 24: the one that knows SHA-256
            r.PersistKeyInCsp = false;
            r.ImportParameters(k);
            return r;
        }
    }

    static class Apk
    {
        public const string Pkg = "com.rustltd.h3vr2", Lib = "lib/arm64-v8a/", Mark = "h3coop/version.txt";
        const uint V2 = 0x7109871a, RsaSha256 = 0x0103;

        public static bool IsGame(Zip z) { return z.Find(Lib + "libil2cpp.so") != null && z.Find(Lib + "libmain.so") != null; }
        public static string Version(Zip z) { Entry e = z.Find(Mark); return e == null ? null : Encoding.UTF8.GetString(e.Content()).Trim(); }

        static byte[] Bake(byte[] so)   // the settings block in libh3coop.so, as patch_apk.py writes it
        {
            byte[] magic = Encoding.ASCII.GetBytes("H3COOPCFG1\n"), text = Encoding.ASCII.GetBytes("H3COOPCFG1\nsync_seed=1\ncolor=0.2,0.8,1.0\n"), r = (byte[])so.Clone();
            for (int i = 0; i + 512 <= r.Length; i++)
            {
                int j = 0;
                while (j < magic.Length && r[i + j] == magic[j]) j++;
                if (j < magic.Length) continue;
                Array.Clear(r, i, 512);
                text.CopyTo(r, i);
                return r;
            }
            throw new Exception("libh3coop.so has no settings block: wrong file?");
        }

        // the manifest with the permission for the microphone, for voice chat, as patch_apk.py's with_microphone
        const string Microphone = "android.permission.RECORD_AUDIO";
        public static byte[] WithMicrophone(byte[] x)
        {
            string odd = "the game's manifest has another form now";
            List<byte[]> r = new List<byte[]>();
            List<string> pool = null;
            int fresh = -1, last = 0;
            for (int c = 8; c < x.Length; )
            {
                int type = BitConverter.ToUInt16(x, c), head = BitConverter.ToUInt16(x, c + 2), size = BitConverter.ToInt32(x, c + 4);
                if (size < 8 || c + size > x.Length) throw new Exception("the game's manifest is broken");
                byte[] piece = Cut(x, c, size);
                if (type == 0x0001)
                {
                    int n = BitConverter.ToInt32(x, c + 8), flags = BitConverter.ToInt32(x, c + 16), start = BitConverter.ToInt32(x, c + 20);
                    if (BitConverter.ToInt32(x, c + 12) != 0 || (flags & 0x100) != 0) throw new Exception(odd);
                    pool = new List<string>();
                    for (int i = 0; i < n; i++)
                    {
                        int o = c + start + BitConverter.ToInt32(x, c + head + 4 * i);
                        pool.Add(Encoding.Unicode.GetString(x, o + 2, 2 * BitConverter.ToUInt16(x, o)));
                    }
                    if (pool.Contains(Microphone)) return x;
                    byte[] word = Join(BitConverter.GetBytes((ushort)Microphone.Length), Encoding.Unicode.GetBytes(Microphone + "\0"));
                    byte[] data = Join(Cut(x, c + start, size - start), word, new byte[(4 - word.Length % 4) % 4]);
                    byte[] offsets = Join(Cut(x, c + head, 4 * n), N32((uint)(size - start)));
                    fresh = n;
                    piece = Join(Cut(x, c, 4), N32((uint)(head + offsets.Length + data.Length)), N32((uint)n + 1), N32(0), N32((uint)flags), N32((uint)(head + offsets.Length)), N32(0), offsets, data);
                }
                r.Add(piece);
                if (type == 0x0103 && fresh >= 0 && pool[BitConverter.ToInt32(x, c + head + 4)] == "uses-permission")
                {
                    byte[] copy = Cut(x, last, BitConverter.ToInt32(x, last + 4));
                    if (copy.Length != 56 || pool[BitConverter.ToInt32(copy, 44)] != "android.permission.INTERNET") throw new Exception(odd);
                    N32((uint)fresh).CopyTo(copy, 44);
                    N32((uint)fresh).CopyTo(copy, 52);
                    r.Add(copy);
                    r.Add(piece);
                    fresh = -1;
                }
                last = c;
                c += size;
            }
            if (pool == null || fresh >= 0) throw new Exception(odd);
            byte[] all = Join(Cut(x, 0, 8), Join(r.ToArray()));
            N32((uint)all.Length).CopyTo(all, 4);
            return all;
        }
        static byte[] Cut(byte[] b, int at, int n) { byte[] r = new byte[n]; Buffer.BlockCopy(b, at, r, 0, n); return r; }

        static List<Entry> Game(Zip z)   // the game's own entries, from the store's copy or from one with H3-Linked in it
        {
            bool patched = z.Find(Lib + "libmain_orig.so") != null;
            List<Entry> r = new List<Entry>();
            foreach (Entry e in z.Entries)
            {
                if (Regex.IsMatch(e.Name, @"^META-INF/.*\.(SF|RSA|DSA|EC|MF)$", RegexOptions.IgnoreCase) || e.Name.StartsWith("h3coop/")) continue;
                if (patched && (e.Name == Lib + "libmain.so" || e.Name == Lib + "libh3coop.so")) continue;
                r.Add(patched && e.Name == Lib + "libmain_orig.so" ? e.As(Lib + "libmain.so") : e);
            }
            return r;
        }

        public static List<Part> Patch(byte[] apk, byte[] libmain, byte[] libh3coop, string version, Key key)
        {
            Zip z = Zip.Read(apk);
            if (z.Find(Lib + "libil2cpp.so") == null) throw new Exception("this doesn't look like H3VR2 for Quest");
            List<Entry> items = new List<Entry>();
            bool found = false;
            foreach (Entry it in Game(z))
            {
                if (it.Name == "AndroidManifest.xml") { items.Add(Zip.New(it.Name, WithMicrophone(it.Content()), it.Method == 0 ? 0 : 8, it)); continue; }
                if (it.Name != Lib + "libmain.so") { items.Add(it); continue; }
                found = true;
                int method = it.Method == 0 ? 0 : 8;
                items.Add(it.As(Lib + "libmain_orig.so"));
                items.Add(Zip.New(Lib + "libmain.so", libmain, method, it));
                items.Add(Zip.New(Lib + "libh3coop.so", Bake(libh3coop), method, it));
            }
            if (!found) throw new Exception("the game has no libmain.so");
            items.Add(Zip.New(Mark, Encoding.UTF8.GetBytes(version + "\n"), 8, null));
            int cdAt, cdLen;
            List<Part> parts = Zip.Write(items, out cdAt, out cdLen);
            return Sign(parts, items.Count, cdAt, cdLen, key);
        }

        // ---- APK Signature Scheme v2: https://source.android.com/docs/security/features/apksigning/v2
        static byte[] Join(params byte[][] a) { using (MemoryStream m = new MemoryStream()) { foreach (byte[] x in a) m.Write(x, 0, x.Length); return m.ToArray(); } }
        static byte[] N32(uint n) { return BitConverter.GetBytes(n); }
        static byte[] N64(long n) { return BitConverter.GetBytes(n); }
        static byte[] Lp(byte[] b) { return Join(N32((uint)b.Length), b); }
        static byte[] Seq(params byte[][] a) { byte[][] r = new byte[a.Length][]; for (int i = 0; i < a.Length; i++) r[i] = Lp(a[i]); return Lp(Join(r)); }

        const int MB = 1024 * 1024;
        static void Digest(SHA256 sha, List<Part> parts, List<byte[]> into)   // one section, in chunks of 1 MB
        {
            long left = 0;
            foreach (Part p in parts) left += p.Len;
            byte[] chunk = new byte[MB + 5];
            chunk[0] = 0xa5;
            int part = 0, at = 0;
            while (left > 0)
            {
                int want = (int)Math.Min(MB, left), have = 0;
                N32((uint)want).CopyTo(chunk, 1);
                while (have < want)
                {
                    Part p = parts[part];
                    int n = Math.Min(want - have, p.Len - at);
                    Buffer.BlockCopy(p.B, p.At + at, chunk, 5 + have, n);
                    have += n; at += n;
                    if (at == p.Len) { part++; at = 0; }
                }
                into.Add(sha.ComputeHash(chunk, 0, want + 5));
                left -= want;
            }
        }
        static byte[] Content(List<Part> head, List<Part> cd, byte[] end)
        {
            using (SHA256 sha = SHA256.Create())
            {
                List<byte[]> d = new List<byte[]>();
                Digest(sha, head, d); Digest(sha, cd, d); Digest(sha, new List<Part> { new Part(end) }, d);
                d.Insert(0, N32((uint)d.Count)); d.Insert(0, new byte[] { 0x5a });
                return sha.ComputeHash(Join(d.ToArray()));
            }
        }

        static List<Part> Sign(List<Part> parts, int count, int cdAt, int cdLen, Key key)
        {
            List<Part> head = parts.GetRange(0, count * 4), cd = parts.GetRange(count * 4, count * 2);
            byte[] digest = Content(head, cd, Zip.End(count, cdLen, (uint)cdAt));
            byte[] signed = Join(Seq(Join(N32(RsaSha256), Lp(digest))), Seq(key.Cert), Seq());
            byte[] signer = Join(Lp(signed), Seq(Join(N32(RsaSha256), Lp(key.Sign(signed)))), Lp(key.Spki));
            byte[] value = Seq(signer), pair = Join(N64(4 + value.Length), N32(V2), value);
            long size = pair.Length + 24;
            byte[] block = Join(N64(size), pair, N64(size), Encoding.ASCII.GetBytes("APK Sig Block 42"));
            List<Part> r = new List<Part>(head);
            r.Add(new Part(block));
            r.AddRange(cd);
            r.Add(new Part(Zip.End(count, cdLen, (uint)(cdAt + block.Length))));
            return r;
        }

        class Rd   // reads length-prefixed things, never past their end
        {
            readonly byte[] b; int p; readonly int end;
            public Rd(byte[] b) { this.b = b; end = b.Length; }
            public bool More { get { return p < end; } }
            public byte[] Take(long n) { if (n < 0 || n > end - p) throw new Exception("the signature is cut off"); byte[] r = new byte[n]; Buffer.BlockCopy(b, p, r, 0, (int)n); p += (int)n; return r; }
            public uint U32() { return BitConverter.ToUInt32(Take(4), 0); }
            public byte[] Lp() { return Take(U32()); }
        }

        // The certificate an APK is signed with (v2), or null. check: the whole signature has to be right as well.
        public static byte[] Signer(Zip z, bool check)
        {
            if (z.SigAt < 0) { if (check) throw new Exception("no v2 signature"); return null; }
            byte[] value = null;
            for (int p = z.SigAt + 8; p + 12 <= z.CdAt - 24; )
            {
                long len = BitConverter.ToInt64(z.Buf, p);
                if (len < 4 || len > z.CdAt - p) break;
                if (BitConverter.ToUInt32(z.Buf, p + 8) == V2) { value = new byte[len - 4]; Buffer.BlockCopy(z.Buf, p + 12, value, 0, value.Length); break; }
                p += (int)(8 + len);
            }
            if (value == null) { if (check) throw new Exception("no v2 signature"); return null; }
            Rd s = new Rd(new Rd(new Rd(value).Lp()).Lp());
            byte[] signed = s.Lp(), sigs = s.Lp(), spki = s.Lp();
            Rd sd = new Rd(signed), digests = new Rd(sd.Lp());
            byte[] cert = new Rd(sd.Lp()).Lp();
            if (!check) return cert;
            Rd d = new Rd(digests.Lp()), g = new Rd(new Rd(sigs).Lp());
            if (d.U32() != RsaSha256 || g.U32() != RsaSha256) throw new Exception("not an RSA/SHA-256 signature");
            if (!Key.Verify(Public(spki), signed, g.Lp())) throw new Exception("the signature doesn't match");
            byte[] end = new byte[22];
            Buffer.BlockCopy(z.Buf, z.EndAt, end, 0, 22);
            Zip.Put32(end, 16, (uint)z.SigAt);
            if (!Same(Content(new List<Part> { new Part(z.Buf, 0, z.SigAt) }, new List<Part> { new Part(z.Buf, z.CdAt, z.CdLen) }, end), d.Lp())) throw new Exception("the content doesn't match its signature");
            return cert;
        }
        static RSAParameters Public(byte[] spki)   // SEQ { SEQ algorithm, BITS { SEQ { n, e } } }: the key at its end
        {
            int at = 0;
            Func<int, int> open = delegate(int tag) { if (spki[at++] != tag) throw new Exception("the public key can't be read"); int n = spki[at++]; if (n >= 0x80) { int k = n & 0x7f; n = 0; while (k-- > 0) n = n << 8 | spki[at++]; } return n; };
            open(0x30); int alg = open(0x30); at += alg; open(0x03); at++; open(0x30);
            Func<byte[]> num = delegate { int n = open(2), from = at; at += n; while (n > 1 && spki[from] == 0) { from++; n--; } byte[] v = new byte[n]; Buffer.BlockCopy(spki, from, v, 0, n); return v; };
            RSAParameters r = new RSAParameters();
            r.Modulus = num(); r.Exponent = num();
            return r;
        }
        public static bool Same(byte[] a, byte[] b)
        {
            if (a == null || b == null || a.Length != b.Length) return false;
            for (int i = 0; i < a.Length; i++) if (a[i] != b[i]) return false;
            return true;
        }
    }
}
