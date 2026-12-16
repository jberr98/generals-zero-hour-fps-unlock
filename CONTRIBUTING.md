# Contributing

Pull requests are welcome, especially for **mod compatibility fixes** and edge
cases. The mod is complete as a 1.0 baseline, but community fixes for specific
mods and remaining visual corner cases can be merged while people keep using
and testing them.

## Scope

- **Vanilla first:** the base mod targets vanilla Zero Hour. A contribution
  must not regress vanilla behavior, timing, or determinism.
- **Mod fixes:** mod-specific compatibility fixes (for example ShockWave or
  other classic mods) are accepted as isolated, opt-in changes when possible.
  Do not modify game data files (`.big`/`.gib`, INI, rules, maps); fixes must be
  code-only.
- **Out of scope:** multiplayer, anti-cheat, online services, game assets,
  and non-MIT-compatible code.

## Pull request guidelines

1. Fork the repository and create a branch for your change.
2. Build with `powershell -ExecutionPolicy Bypass -File scripts/build.ps1`.
3. Run `powershell -ExecutionPolicy Bypass -File scripts/test.ps1`.
4. Test in-game with and without the affected mod (and with other tested mods
   if relevant) and keep `fps-unlock.log` output for the PR description.
5. Keep changes minimal and explain:
   - the mod name and version, map/unit/reproduction steps,
   - what the fix changes and why it cannot break vanilla or other mods,
   - before/after observations (log lines and/or screenshots).
6. By submitting a pull request you agree that your contribution is licensed
   under the project's MIT License (see `LICENSE`).

## Current known limitations

The remaining limitations (a few minor 30 Hz animations, mod-specific visual
quirks, single-threaded engine limits in ShockWave 4K, vanilla multiplayer, and
GenTool 8.9 coexistence only) are listed in the README and release notes.
Targeted PRs that improve one of these without changing vanilla behavior are
welcome.
