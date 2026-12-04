"""Rebuild the Kotor Academy Jedi Academy binaries from this source. Windows x64; Visual Studio 2022 with MSVC 14.44 and Windows SDK
10.0.26100.0. Run inside that environment (vcvarsall.bat x64 10.0.26100.0 -vcvars_ver=14.44), from the package root:
    python tools/build.py jagame k1      -> jagame/out/k1/jagamex86_64.dll  (then tools/postlink_k1.py, see BUILD.md)
    python tools/build.py jagame k2      -> jagame/out/k2/jagamex86_64.dll
    python tools/build.py engine k1|k2   -> engine/out/<game>/openjk_sp.x86_64.exe  (put the upstream inputs named in
                                            engine/<game>_link.json into engine/upstream/ first)
Every object in <part>/<game>_commands.json is compiled with its recorded options, then linked in the recorded order."""
import hashlib, json, subprocess, sys
from pathlib import Path
part, g = sys.argv[1:3]
root = Path(__file__).resolve().parent.parent / part
cmds = json.loads((root / (g + "_commands.json")).read_text())
link = json.loads((root / (g + "_link.json")).read_text())
(root / "obj" / g).mkdir(parents=True, exist_ok=True); (root / "out" / g).mkdir(parents=True, exist_ok=True)
for c in cmds:
    rsp = root / "obj" / g / ("%d.rsp" % c["slot"])
    # /FI paths are relative to this part folder, but the compiler looks for a relative forced include next to the source
    # file: pass it as an absolute path.
    opts = [('/FI"%s"' % (root / o[3:].strip('"'))) if o.startswith("/FI") else o for o in c["options"]]
    rsp.write_text(" ".join(opts + ["/c", '"%s"' % c["source"], '/Fo"%s"' % c["object"]]))
    if subprocess.run(["cl.exe", "@" + str(rsp)], cwd=root).returncode:
        sys.exit("compile failed: slot %d %s" % (c["slot"], c["source"]))
if "import_stub" in link:
    subprocess.run(["ml64.exe", "/nologo", "/c", "/Fo" + "obj/%s/imports350.obj" % g, link["import_stub"]["source"]], cwd=root, check=True)
rsp = root / "out" / g / "link.rsp"
rsp.write_text("\n".join(link["options"] + ['"%s"' % o for o in link["objects"]]))
subprocess.run(["link.exe", "/nologo", "@" + str(rsp)], cwd=root, check=True)
out = root / link["output"]
print(out, hashlib.sha256(out.read_bytes()).hexdigest())
print("link output recorded:", link.get("reference_link_output_sha256", "-"), "| shipped:", link["shipped_sha256"])
