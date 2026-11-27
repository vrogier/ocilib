
## Working conventions

- Proposal/design documents go in `.vince/` (git-excluded), NOT `doc/`
- Temporary scripts/scratch files go in `.tmp/`
- Correct branch: `develop-v5.0.0`
- WSL mirror: `/home/vince/dev/ocilib`
- Do NOT auto-sync changed files to the WSL mirror (`/home/vince/dev/ocilib`) — it is a real git checkout; overwriting it causes pull conflicts. Compile-verify on Windows or ask before touching WSL.

## Compile verification

- Strawberry g++ is available: syntax-check C++ snippets with `g++ -fsyntax-only -I include -std=c++17 file.cpp` (put scratch files in `.tmp/`)
