"""Compare Cortex-M0 shell builds in Unicorn using an application configuration.

Requires arm-none-eabi-gcc (nano + nosys), pyelftools and unicorn >= 2.1.
Only run trusted configs and revisions. The test binary uses the example's
credentials and a memory sink. No device or UART is accessed.
"""

import argparse
import json
import struct
import subprocess
import tempfile
from pathlib import Path

from elftools.elf.elffile import ELFFile
from unicorn import UC_ARCH_ARM, UC_HOOK_CODE, UC_MODE_MCLASS, UC_MODE_THUMB, Uc
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_SP, UC_CPU_ARM_CORTEX_M0

ROOT = Path(__file__).resolve().parents[1]
FLAGS = ("COMPACT_OPTIONS", "COMPACT_STATE", "HISTORY_RAM_ONLY", "ANSI_EDIT", "CLEAR_USED_ONLY")
STACK = 0xFA000
STOP = 0xFC000

STUB = r"""
#include "shell.c"

__attribute__((used, externally_visible)) unsigned char output[8192];
volatile unsigned used, length, init;
volatile unsigned char input[512];

int _write(int fd, const char* data, int size) {
    (void)fd;
    if (size < 0 || (unsigned)size > sizeof(output) - used)
        return -1;
    memcpy(output + used, data, size);
    used += size;
    return size;
}

int main(void) {
    if (init)
        return Shell_Init("dev", NULL, NULL, NULL);
    for (unsigned i = 0; i < length; ++i)
        Shell_SendChar((char)input[i]);
    return 0;
}
"""


def compile_elf(out, source, cfg, profile):
    out.mkdir()
    settings = cfg.read_text(encoding="utf-8-sig")
    if any(f"#define WSH_SHELL_{key} " in settings for key in FLAGS):
        raise ValueError("use the original port configuration without the new profile switches")
    if profile in ("compact", "direct"):
        settings = "".join(f"#define WSH_SHELL_{k} 1\n" for k in FLAGS) + settings
    if profile == "direct":
        settings += """
int _write(int, const char*, int);
#define WSH_SHELL_WRITE(data, len) _write(1, (data), (len))
"""
    (out / "wsh_shell_cfg.h").write_text(settings, encoding="utf-8")
    (out / "stub.c").write_text(STUB, encoding="utf-8")
    src = source / "src"
    args = [
        "arm-none-eabi-gcc", "-mcpu=cortex-m0", "-mthumb", "-Os", "-std=gnu11",
        "-ffunction-sections", "-fdata-sections", "-flto=auto", "-fno-fat-lto-objects",
        "-Wall", "-Wextra", "-Werror=overflow", "-Werror=stringop-overread",
        "-Wno-unused-parameter", "-specs=nano.specs", "-specs=nosys.specs",
        "-I.", f"-I{src}", f"-I{source / 'example'}", *sorted(src.glob("*.c")),
        "stub.c", "-Wl,--gc-sections", "-o", "run.elf",
    ]
    result = subprocess.run(args, cwd=out, capture_output=True, text=True)
    if result.returncode:
        raise RuntimeError(result.stderr)
    return out / "run.elf"


class Target:
    def __init__(self, path):
        cpu = self.cpu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
        cpu.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M0)
        cpu.mem_map(0x8000, 0xF8000)
        with path.open("rb") as stream:
            elf = ELFFile(stream)
            for segment in elf.iter_segments():
                if segment["p_type"] == "PT_LOAD":
                    cpu.mem_write(segment["p_vaddr"], segment.data())
            self.symbols = {s.name: s["st_value"] for s in elf.get_section_by_name(".symtab").iter_symbols()}
            self.ram = sum(s["st_size"] for s in elf.get_section_by_name(".symtab").iter_symbols()
                           if s.name in ("Shell", "Shell_HistoryStorage"))
            self.flash = sum(s["sh_size"] for s in elf.iter_sections()
                             if s["sh_flags"] & 2 and s["sh_type"] != "SHT_NOBITS")
        self.metrics = {"flash": self.flash, "shell_ram": self.ram}
        self.send(b"", initialize=True)
        self.send(b"\rroot\r1234\r")

    def send(self, data, label=None, initialize=False):
        if len(data) > 512:
            raise ValueError("input too large")
        cpu, addr = self.cpu, self.symbols
        for key, value in (("init", int(initialize)), ("length", len(data)), ("used", 0)):
            cpu.mem_write(addr[key], struct.pack("<I", value))
        if data:
            cpu.mem_write(addr["input"], data)
        cpu.reg_write(UC_ARM_REG_SP, STACK)
        cpu.reg_write(UC_ARM_REG_LR, STOP | 1)
        count = 0

        def step(*_):
            nonlocal count
            count += 1

        if label:
            cpu.mem_write(STACK - 4096, b"\xa5" * 4096)
            hook = cpu.hook_add(UC_HOOK_CODE, step)
            cpu.ctl_flush_tb()
        cpu.emu_start(addr["main"] | 1, STOP, count=10_000_000)
        if cpu.reg_read(UC_ARM_REG_PC) != STOP:
            raise RuntimeError("execution limit exceeded")
        size = struct.unpack("<I", cpu.mem_read(addr["used"], 4))[0]
        if label:
            cpu.hook_del(hook)
            cpu.ctl_flush_tb()
            touched = len(bytes(cpu.mem_read(STACK - 4096, 4096)).lstrip(b"\xa5"))
            self.metrics[label] = {"instructions": count, "stack_touched": touched, "tx": size}
        return bytes(cpu.mem_read(addr["output"], size)) if size else b""

    def run(self):
        self.send(b"wsh --pin")
        self.send(b"g", "echo")
        if b"pong" not in self.send(b"\r", "enter"):
            raise RuntimeError("expected the example login and wsh --ping")
        if b"wsh --ping" not in self.send(b"\x1b[A", "up"):
            raise RuntimeError("history recall failed")
        self.send(b"\x1b[B", "down")
        self.send(b"\x03" + b"a" * 65 + b"\x1b[D" * 64)
        self.send(b"x", "insert")
        self.send(b"\x7f", "backspace")
        self.send(b"\x1b[3~", "delete")
        self.send(b"\x03wsh user list --format sh")
        self.send(b"\t", "tab")
        self.send(b"\x03")
        # No intentional terminal differences in this transcript.
        chunks = [b"wsh --ping\r", b"wsh -h\r", b"wsh user list\r", b"wsh user whoami\r",
                  b"wsh user list --format s\t", b"\x03", b"wsh tokenize\r", b"one two\r",
                  b"\x03", b"wsh history clear\r"]
        chunks += [b"wsh --ping\r", b"wsh\r", b"wsh history list\r", b"\x1b[A",
                   b"\x1b[A", b"\x1b[B", b"\x03"] * 20
        chunks += [b"wsh --ping" + b" " * n + b"\r" for n in (117, 118)]
        chunks += [b"wsh --ping\r", b"\x04"]
        return [self.send(chunk) for chunk in chunks]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--config", type=Path, required=True, help="128-byte input, history, default commands")
    parser.add_argument("--baseline", required=True, help="trusted git revision, e.g. 468f340")
    parser.add_argument("--check", action="store_true", help="check size, hot paths and peak stack against baseline")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as work:
        work = Path(work)
        old = work / "old"
        names = subprocess.check_output(
            ["git", "ls-tree", "-r", "--name-only", args.baseline, "src", "example"], cwd=ROOT, text=True
        )
        for name in names.splitlines():
            if name.endswith((".h", ".c")):
                path = old / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(subprocess.check_output(["git", "show", f"{args.baseline}:{name}"], cwd=ROOT))
        results = {}
        for profile in ("baseline", "compatible", "compact", "direct"):
            source = old if profile == "baseline" else ROOT
            device = Target(compile_elf(work / profile, source, args.config, profile))
            output = device.run()
            if profile == "baseline":
                expected = output
            elif output != expected:
                idx = next(i for i, pair in enumerate(zip(output, expected)) if pair[0] != pair[1])
                raise SystemExit(f"{profile}: differing output at input {idx + 1}")
            results[profile] = device.metrics
        print(json.dumps(results, indent=2))
        if args.check:
            base = results["baseline"]

            def peak(row):
                return max(v["stack_touched"] for v in row.values() if isinstance(v, dict))

            for name in ("compact", "direct"):
                current = results[name]
                for key in ("echo", "enter", "up", "down", "insert", "backspace", "delete", "tab"):
                    if current[key]["instructions"] >= base[key]["instructions"]:
                        raise SystemExit(f"{name}: no improvement in {key}")
                if current["insert"]["tx"] != 4 or current["backspace"]["tx"] != 4:
                    raise SystemExit(f"{name}: terminal edit was not four bytes")
                if not 0 < current["shell_ram"] < base["shell_ram"]:
                    raise SystemExit(f"{name}: missing or oversized shell state")
                if current["flash"] > base["flash"] or peak(current) > peak(base):
                    raise SystemExit(f"{name}: size or peak stack regression")


if __name__ == "__main__":
    main()
