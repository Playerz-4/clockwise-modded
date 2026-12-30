#!/usr/bin/env python3
"""src/mods_files.h from src/mods.lua, mods/README.md and mods/*.lua and mods/*/ (the examples; the folders become zips. "builtin": true in a manifest: it is in the mods folder from the start, switched off). Run after changing any of them."""
import glob, io, json, os, re, zipfile, zlib
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
def arr(name, d):
    return "static const unsigned char %s[%d] = {\n" % (name, len(d)) + "\n".join(",".join(map(str, d[i:i + 32])) + "," for i in range(0, len(d), 32)) + "\n};\n"
def rd(p): return open(p, "rb").read().replace(b"\r\n", b"\n")
out = "/* made by tools/embed_mods.py, do not edit */\n" + arr("MOD_PRELUDE", rd("src/mods.lua")) + arr("MOD_README", rd("mods/README.md"))
ex = []
def pack(folder):
    """The same bytes every time. Stored, not squeezed: pictures do not get smaller, and other versions of zlib give other bytes."""
    b = io.BytesIO()
    with zipfile.ZipFile(b, "w") as z:
        for p in sorted(glob.glob(folder + "/**/*", recursive=True)):
            if os.path.isfile(p):
                i = zipfile.ZipInfo(os.path.relpath(p, "mods").replace(os.sep, "/"), (2026, 1, 1, 0, 0, 0)); i.create_system = 3; i.external_attr = 0o644 << 16
                z.writestr(i, open(p, "rb").read() if p.endswith(".png") else rd(p))
    return b.getvalue()
for p in sorted(glob.glob("mods/*.lua") + glob.glob("mods/*/main.lua")):
    if p.endswith("/main.lua") or p.endswith("\\main.lua"):
        f = os.path.dirname(p); n = os.path.basename(f); d = pack(f); j = json.load(open(f + "/manifest.json")); about = j["description"]
        c = n.replace("-", "_"); out += arr("MOD_EX_" + c, d); ex.append('    { "%s", "zip", %s, MOD_EX_%s, sizeof MOD_EX_%s, %d },' % (n, json.dumps(about), c, c, zlib.crc32(d) >> 1 | 1 if j.get("builtin") else 0)); continue
    n = os.path.basename(p)[:-4]; d = rd(p); about = re.search(rb'about = "([^"]*)"', d).group(1).decode()
    out += arr("MOD_EX_" + n, d); ex.append('    { "%s", "lua", %s, MOD_EX_%s, sizeof MOD_EX_%s, 0 },' % (n, json.dumps(about), n, n))
out += "static const struct { const char *name, *ext, *about; const unsigned char *d; size_t n; int built; /* a built-in one: its sum */ } MOD_EXAMPLE[] = {\n" + "\n".join(ex) + "\n};\n#define MOD_EXAMPLES %d\n" % len(ex)
open("src/mods_files.h", "w", newline="\n").write(out)
print("src/mods_files.h:", len(ex), "examples")
