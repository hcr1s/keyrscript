# Local workspace

This folder is for files used on this computer. Git tracks only this note.

- `build/` — compiled executable, native tests, packages, and checksums.
- `scratch/` — scripts and fixtures you want to try locally.
- `archive/` — older output kept during the project cleanup, including the former C# build folders and release files.

Run `tools/build.ps1` to rebuild `build/senda.exe`, or `tests/smoke.ps1` to build and check it. Nothing in these folders is needed in a Git commit. Release archives are assembled from tracked source, docs, examples, and licenses.
