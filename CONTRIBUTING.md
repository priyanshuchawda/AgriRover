# Contributing

## Before you change code

1. Read `AGENTS.md`, `docs/architecture.md` and `docs/safety.md`.
2. Inspect `docs/hardware_requirements.md`. Do not fill unknowns with guesses.
3. Make one logical change per commit. Use Conventional Commits, e.g.
   `feat(core): add pump cooldown policy`, `test: cover watchdog timeout`.

## Required checks

```powershell
pio test -e native -f test_native
pio run -e native_sim -t exec
pio run -e nodemcuv2
```

Optional static analysis:

```powershell
cppcheck --enable=warning,style --std=c++17 lib src simulation test
```

## Hardware rules

- Never flash, upload or energize a board without explicit owner approval.
- Never invent pin numbers, register addresses or electrical ratings.
- Real drivers must stay disabled until their hardware data is confirmed.

## Documentation

Update the affected doc in the same commit. State clearly whether a change is
implemented, simulated, compiled, or physically verified.
