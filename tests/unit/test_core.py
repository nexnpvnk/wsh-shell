"""Native C regression checks with both the default and small-MCU settings."""

import os
import re
import shlex
import subprocess
from pathlib import Path

import pytest


@pytest.mark.parametrize("profile", ["default", "mcu", "flat", "no-menu", "no-tokenize"])
def test_core(tmp_path: Path, profile: str) -> None:
    src = Path(__file__).resolve().parents[2] / "src"
    cfg = (src / "wsh_shell_cfg_def.h").read_text(encoding="utf-8")
    settings = {
        "default": {},
        "no-menu": {"CMD_USER_ENABLE": 0, "CMD_HISTORY_ENABLE": 0, "CMD_TOKENIZE_ENABLE": 0},
        "no-tokenize": {
            "CMD_TOKENIZE_ENABLE": 0,
            "COMPACT_STATE": 1,
            "INTR_BUFF_LEN": 512,
            "AUTOCOMPLETE_PAD_LEN": 48,
        },
        "mcu": {
            "INTR_BUFF_LEN": 256,
            "HISTORY_BUFF_SIZE": 128,
            "AUTOCOMPLETE_MAX_CANDIDATES": 8,
            "PS1_MAX_LEN": 64,
            "SESSION": 0,
            "OPTION_FLOAT_ENABLE": 0,
            "COMPACT_OPTIONS": 1,
            "COMPACT_STATE": 1,
            "ANSI_EDIT": 1,
            "HISTORY_RAM_ONLY": 1,
            "CLEAR_USED_ONLY": 1,
        },
        "flat": {"SUBCOMMANDS": 0, "PS1_CUSTOM": 0, "PROMPT_WAIT": 0, "DEL_7F_FORWARD": 1, "ANSI_EDIT": 1},
    }
    for key, value in settings[profile].items():
        cfg, count = re.subn(
            rf"^(#define\s+WSH_SHELL_{key}\s+)\d+", rf"\g<1>{value}", cfg, flags=re.MULTILINE
        )
        assert count == 1
    if profile == "mcu":
        cfg += "\n#define WSH_SHELL_WRITE(p, n) fwrite((p), 1, (n), stdout)\n"
    if profile == "flat":
        cfg += "\n#define WSH_SHELL_PUTC(c) putchar(c)\n"
    (tmp_path / "wsh_shell_cfg.h").write_text(cfg, encoding="utf-8")
    exe = tmp_path / ("core.exe" if os.name == "nt" else "core")
    subprocess.run(
        [
            *shlex.split(os.environ.get("CC", "gcc")),
            "-std=gnu11",
            "-O2",
            "-UNDEBUG",
            "-Wno-error=date-time",
            "-DWSH_SHELL_ASSERT_ENABLE",
            f"-I{tmp_path}",
            f"-I{src}",
            str(Path(__file__).with_name("core.c")),
            *map(str, sorted(src.glob("*.c"))),
            "-o",
            str(exe),
        ],
        check=True,
        cwd=tmp_path,
    )
    result = subprocess.run([str(exe)], capture_output=True, timeout=10, cwd=tmp_path)
    assert result.returncode == 0, result.stderr
    assert b"History cleared" not in result.stdout
    assert b"private" not in result.stdout
    assert (b"\x1b[@b" in result.stdout) == (profile in ("mcu", "flat"))
    assert (b"\b\x1b[P" in result.stdout) == (profile in ("mcu", "flat"))
    assert b"*******" in result.stdout
    assert b"\x1b[P" in result.stdout and b"\x00" not in result.stdout
