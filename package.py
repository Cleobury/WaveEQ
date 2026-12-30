"""Zips the built plugin with its readme, licences and source."""
import pathlib, zipfile
root = pathlib.Path(__file__).parent
files = {"WaveEQ.vst3/Contents/x86_64-win/WaveEQ.vst3": "build/WaveEQ.vst3/Contents/x86_64-win/WaveEQ.vst3",
         "README.txt": "release-readme.txt", "LICENSE.md": "LICENSE.md"}
for folder in ("licences", "src", "tests"):
    for f in sorted((root / folder).iterdir()):
        files[f"licences/{f.name}" if folder == "licences" else f"source/{folder}/{f.name}"] = f"{folder}/{f.name}"
for f in ("build.sh", "setup.sh", "package.py", ".gitmodules"):
    files[f"source/{f}"] = f
with zipfile.ZipFile(root / "build/WaveEQ.zip", "w", zipfile.ZIP_DEFLATED) as z:
    for name, path in files.items():
        z.write(root / path, name)
print("Built build/WaveEQ.zip")
