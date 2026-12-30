# Building and testing

WaveEQ is a Windows plugin that is built on Linux. WSL, macOS and Git Bash should work too, but are untested. The only tools you need are Git, Bash, Python 3 and Zig, which supplies the compiler.

```bash
pip install ziglang==0.17.1
git clone https://github.com/Cleobury/WaveEQ
cd WaveEQ
./setup.sh           # fetches the pinned libraries
./build.sh           # build/WaveEQ.vst3
```

Copy `build/WaveEQ.vst3` into `C:\Program Files\Common Files\VST3` with Wave Link closed.

| Command | What it does |
| --- | --- |
| `./build.sh test` | Builds and runs the audio tests on this machine |
| `./build.sh host` | Builds the test mixer, `build/host_test.exe` |
| `./build.sh package` | Builds the plugin and makes `build/WaveEQ.zip` |

## Tests

**Audio tests** check that what you hear matches the drawn curve for every profile at three sample rates, that Flat is bit-exact, that the movers act on the right moments, and that switching doesn't click.

**The test mixer** loads the plugin on four channels in Windows, clicks through the window and checks the results. It saves a picture at each step.

```bat
build\host_test.exe build\WaveEQ.dll
```

> [!WARNING]
> The test mixer deletes `%APPDATA%\WaveEQ\settings.txt` when it starts. Back yours up first. Its two extra modes also create sample game folders on `C:` and change Steam's saved folder in the registry. Only use those in Wine or a virtual machine.

| Mode | What it does |
| --- | --- |
| `host_test.exe build\WaveEQ.dll second` | Tests a restart, finding games, the file selector and game switching. Run it after the plain test, in Wine |
| `host_test.exe build\WaveEQ.dll shots` | Makes the pictures used in these docs, at double size |

Everything except `second` runs on every push, and the pictures are attached to each build.

## Releasing

1. Change `WEQ_VERSION` in `src/shared.hpp` and the version in `release-readme.txt`.
2. Update `CHANGELOG.md` and `release-notes.md`.
3. Push a tag such as `v0.3.0`, or publish a release with that tag on GitHub. `WaveEQ.zip` is attached once the build and tests pass.
