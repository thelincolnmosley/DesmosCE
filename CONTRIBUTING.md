# Contributing

Thanks for helping! Please read [AGENTS.md](AGENTS.md) first; it lists the build steps and the hard limits (binary size, no printf, timer-gated input).

1. Fork and branch from `main`.
2. Build with `make` and keep **0 warnings**.
3. Check `bin/DESMOS.map`: uncompressed size must stay under 64,500 bytes.
4. Verify UI changes in CEmu (`tools/cemu_shot.py`) and attach a screenshot to your PR.
5. Confirm `2nd`+`mode` exits cleanly to the home screen.
6. Open a PR using the template.

Bugs and ideas go in Issues. Please don't commit ROM images, built binaries, or `tests/` output.
