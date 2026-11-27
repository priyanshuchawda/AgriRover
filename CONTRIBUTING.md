# Contributing

## Before you change code

1. Read `AGENTS.md`, `docs/architecture.md` and `docs/safety.md`.
2. Inspect `docs/hardware_requirements.md`. Do not fill unknowns with guesses.
3. Make one logical change per commit. Use Conventional Commits, e.g.
   `feat(core): add pump cooldown policy`, `test: cover watchdog timeout`.
4. Add a regression test for every corrected defect. Do not weaken a test to
   make it pass.

## Required checks

Fedora, Ubuntu, Git Bash or WSL:

```bash
bash scripts/test_native.sh
bash scripts/run_simulation.sh
bash scripts/build_firmware.sh
bash scripts/build_bridge.sh
bash scripts/run_api_tests.sh
bash scripts/static_analysis.sh
```

Windows PowerShell:

```powershell
.\scripts\test_native.ps1
.\scripts\run_simulation.ps1
.\scripts\build_firmware.ps1
.\scripts\build_bridge.ps1
.\scripts\run_api_tests.ps1
.\scripts\static_analysis.ps1
```

Recommended before a release or docs/status change:

```bash
bash scripts/run_browser_tests.sh
bash scripts/run_coverage.sh
bash scripts/run_asan.sh        # Ubuntu/Fedora/WSL only
```

Equivalent PowerShell scripts exist for browser tests and coverage. See
`docs/host_setup.md`.

## Hardware rules

- Never flash, upload or energize a board without explicit owner approval.
- Never invent pin numbers, register addresses or electrical ratings.
- Real drivers must stay disabled until their hardware data is confirmed.
- No production Wi-Fi credentials, tokens or calibration secrets in Git.

## Documentation

Update affected docs and status tables in the same commit. State clearly
whether a change is implemented, simulated, compiled, or physically verified.
Keep README, `docs/roadmap.md`, `docs/safety.md`, `docs/host_setup.md` and
`docs/memory_budget.md` consistent with the code.
