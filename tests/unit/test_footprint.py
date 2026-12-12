"""Only live contributions from shell objects count towards the footprint."""

import runpy
from pathlib import Path


def test_parse_map(tmp_path: Path) -> None:
    script = Path(__file__).resolve().parents[2] / "utils" / "measure-footprint.py"
    parse_map = runpy.run_path(str(script))["parse_map"]
    map_file = tmp_path / "test.map"
    map_file.write_text(
        """Discarded input sections
 .text.unused 0x0000 0x100 shell.o
Linker script and memory map
 .text.handler
                0x1000 0x20 C:/temp dir/shell.o
 .text 0x1020 0x80 stub.o
 .rodata.str1.4 0x1100 0x04 shell.o
 .data 0x2000 0x08 shell.o
 .bss.users 0x2008 0x10 shell.o
 .ARM.attributes 0x0000 0x1f shell.o
 .comment 0x0000 0x22 shell.o
""",
        encoding="utf-8",
    )
    assert parse_map(map_file, {"shell.o"}) == (44, 24)
