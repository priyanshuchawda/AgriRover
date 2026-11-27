# Host setup — Ubuntu, Fedora and Windows

The ESP8266 NodeMCU remains the only firmware target. These instructions set
up the **host** tools used to test the portable core, simulation and local
dashboard. No board needs to be connected, and nothing is flashed.

PlatformIO Core 6.1.19, Unity 2.6.1, pytest 9.0.1, Playwright 1.57.0 and gcovr
8.8 are pinned in `requirements-test.txt` and `platformio.ini`.

## Ubuntu 22.04 / 24.04

```bash
sudo apt update
sudo apt install -y python3 python3-venv python3-pip gcc g++ make git cppcheck
python3 -m venv .venv
. .venv/bin/activate
python -m pip install --upgrade pip
python -m pip install -r requirements-test.txt
python -m playwright install --with-deps chromium
```

## Fedora 40 / 41

```bash
sudo dnf install -y python3 python3-pip gcc-c++ make git cppcheck
python3 -m venv .venv
. .venv/bin/activate
python -m pip install --upgrade pip
python -m pip install -r requirements-test.txt
python -m playwright install --with-deps chromium
```

## Windows PowerShell

```powershell
py -3 -m venv .venv
.\.venv\Scripts\Activate.ps1
python -m pip install --upgrade pip
python -m pip install -r requirements-test.txt
python -m playwright install chromium
```

The normal `native`, `native_coverage`, `native_sim`, `native_bridge` and
`nodemcuv2` environments work on all three hosts. The MinGW GCC installed in
this workspace has no `libasan`/`libubsan` runtime, so run
`scripts/run_asan.sh` on Ubuntu, Fedora, WSL or in CI.

## Helper scripts

Fedora, Ubuntu, Git Bash and WSL:

```bash
bash scripts/test_native.sh
bash scripts/run_asan.sh        # Ubuntu/Fedora/WSL only
bash scripts/run_simulation.sh
bash scripts/static_analysis.sh
bash scripts/build_firmware.sh
bash scripts/build_bridge.sh
bash scripts/run_api_tests.sh
bash scripts/run_browser_tests.sh
bash scripts/run_coverage.sh
bash scripts/check_all.sh       # everything except ASan and browser tests
```

Windows PowerShell:

```powershell
.\scripts\test_native.ps1
.\scripts\run_simulation.ps1
.\scripts\static_analysis.ps1
.\scripts\build_firmware.ps1
.\scripts\build_bridge.ps1
.\scripts\run_api_tests.ps1
.\scripts\run_browser_tests.ps1
.\scripts\run_coverage.ps1
.\scripts\check_all.ps1
```

The browser suite needs a Playwright Chromium browser once per host. The
dashboard server binds to `127.0.0.1` only. If `python` is not on `PATH` for a
POSIX shell, set `PYTHON` to the interpreter inside `.venv`.
