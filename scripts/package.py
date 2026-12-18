"""Build the release files from this repository: trinket-v1.0.0.zip (a complete installation), trinket.pack and
SHA256SUMS.txt. Needs only Python 3, and is deterministic.
   python3 -I scripts/package.py <output directory>"""
import hashlib, os, sys, zipfile
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
out = sys.argv[1]
top = "trinket-v1.0.0"
def read(p): return open(os.path.join(root, p), "rb").read()
readme = read("README.md").decode()
readme = readme[:readme.index("<!-- download -->")] + readme[readme.index("<!-- /download -->") + len("<!-- /download -->\n\n"):]
files = {"trinket.pack": read("dist/trinket.pack")}
for name in sorted(os.listdir(os.path.join(root, "library", "trinket"))):
    if name.endswith(".fnr"):
        files["trinket/" + name] = read("library/trinket/" + name)
assert sum(1 for n in files if n.startswith("trinket/")) == 415
files["README.md"] = readme.encode()
for name in ("INSTALLATION.md", "KNOWN_LIMITATIONS.md", "TESTING.md", "CHANGELOG.md", "CREDITS.md", "NOTICE.md", "LICENSE",
             "LICENSE-SAMPLES.md", "docs/MANUAL.md", "docs/SOURCES.md", "licenses/VCSL-LICENSE.txt"):
    files[name] = read(name)
for name in sorted(os.listdir(os.path.join(root, "docs", "pictures"))):
    files["docs/pictures/" + name] = read("docs/pictures/" + name)
sums = "".join("%s  %s\n" % (hashlib.sha256(files[n]).hexdigest(), n) for n in sorted(n for n in files if n == "trinket.pack" or n.startswith("trinket/")))
files["SHA256SUMS.txt"] = sums.encode()
os.makedirs(out, exist_ok=True)
path = os.path.join(out, top + ".zip")
with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
    for name in sorted(files):
        i = zipfile.ZipInfo(top + "/" + name, (2026, 1, 1, 0, 0, 0)); i.compress_type = zipfile.ZIP_DEFLATED; i.external_attr = 0o644 << 16
        z.writestr(i, files[name])
with open(os.path.join(out, "trinket.pack"), "wb") as f:
    f.write(files["trinket.pack"])
with open(os.path.join(out, "SHA256SUMS.txt"), "w") as f:              # the release's files
    for name in (top + ".zip", "trinket.pack"):
        f.write("%s  %s\n" % (hashlib.sha256(open(os.path.join(out, name), "rb").read()).hexdigest(), name))
print(path)
