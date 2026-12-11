"""Cross-compile the custom CH32X035F7P6 probe with a bare-metal RISC-V GCC."""

import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess


ROOT = Path(__file__).resolve().parent
DEPS = ROOT / ".deps"
OUT = ROOT / "build"
FIRMWARE = ROOT / "firmware"

UPSTREAM = {
    "wch": ("https://github.com/openwch/ch32x035.git", "af1c85f9dada11d71ceaa8866b8874399567e97e"),
    "cmsis-dap": ("https://github.com/ARM-software/CMSIS-DAP.git", "12636590eec66fae2d1bba4518749426ad5a4595"),
    "tinyusb": ("https://github.com/hathach/tinyusb.git", "f2710fc64efe8ead185861ac586bd4d7cf1339c1"),
}


def fetch_dependencies():
    for name, (url, revision) in UPSTREAM.items():
        checkout = DEPS / name
        checkout.mkdir(parents=True, exist_ok=True)
        git = ["git", "-C", str(checkout)]
        if not (checkout / ".git").exists():
            subprocess.run([*git, "init", "-q"], check=True)
        result = subprocess.run([*git, "rev-parse", "--verify", "HEAD"], text=True, capture_output=True)
        if result.stdout.strip() != revision:
            subprocess.run([*git, "fetch", "--depth=1", url, revision], check=True)
            subprocess.run([*git, "checkout", "--detach", "FETCH_HEAD"], check=True)


def find_compiler(explicit):
    if explicit:
        return Path(shutil.which(explicit) or explicit).resolve()
    for command in ("riscv-none-elf-gcc", "riscv-none-embed-gcc", "riscv32-esp-elf-gcc", "riscv64-unknown-elf-gcc"):
        executable = shutil.which(command)
        if executable:
            return Path(executable)
    matches = sorted(Path(r"D:\Espressif\tools\riscv32-esp-elf").glob("*/riscv32-esp-elf/bin/riscv32-esp-elf-gcc.exe"))
    if matches:
        return matches[-1]
    raise SystemExit("Set RISCV_GCC or pass --gcc with the path to a RISC-V GCC executable.")


def prepare_dap_header(source):
    original = source.read_text(encoding="utf-8")
    start = original.index("#if defined(__CC_ARM)", original.index("// Configurable delay for clock generation"))
    end = original.index("// Fixed delay for fast clock generation", start)
    delay = '''__STATIC_FORCEINLINE void PIN_DELAY_SLOW(uint32_t delay) {
  __ASM volatile ("1: addi %0, %0, -1\\n\\t"
                  "bnez %0, 1b"
                  : "+r" (delay));
}

'''
    (OUT / "DAP.h").write_text(original[:start] + delay + original[end:], encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--gcc", default=os.environ.get("RISCV_GCC"))
    parser.add_argument("--fetch", action="store_true", help="Fetch missing upstream dependencies.")
    parser.add_argument("--usb-id", help="Override the private test USB ID, e.g. abcd:1234.")
    args = parser.parse_args()

    if args.fetch:
        fetch_dependencies()
    missing = [name for name in UPSTREAM if not (DEPS / name / ".git").exists()]
    if missing:
        parser.error(f"Missing dependencies {', '.join(missing)}. Run with --fetch.")
    if args.usb_id and not re.fullmatch(r"[0-9a-fA-F]{4}:[0-9a-fA-F]{4}", args.usb_id):
        parser.error("--usb-id requires four hex digits each for the VID and PID.")

    gcc = find_compiler(args.gcc)
    prefix, suffix = gcc.name.rsplit("gcc", 1)
    def tool(name):
        return gcc.with_name(prefix + name + suffix)

    OUT.mkdir(exist_ok=True)

    wch = DEPS / "wch" / "EVT" / "EXAM" / "SRC"
    dap = DEPS / "cmsis-dap" / "Firmware"
    usb = DEPS / "tinyusb" / "src"
    bsp = usb.parent / "hw" / "bsp" / "ch32x035"
    peripheral = wch / "Peripheral"
    prepare_dap_header(dap / "Include" / "DAP.h")

    sources = [*sorted(FIRMWARE.glob("*.c")),
               wch / "Startup" / "startup_ch32x035.S", bsp / "system_ch32x035.c",
               *(peripheral / "src" / f"ch32x035_{name}.c" for name in ("gpio", "rcc", "usart")),
               *(dap / "Source" / f"{name}.c" for name in ("DAP", "SW_DP")),
               *(usb / name for name in ("tusb.c", "common/tusb_fifo.c", "device/usbd.c",
                                         "class/vendor/vendor_device.c", "class/cdc/cdc_device.c",
                                         "portable/wch/usbfs/dcd_wch_usbfs.c"))]
    includes = (FIRMWARE, OUT, usb, bsp, wch / "Core", peripheral / "inc")
    arch = ["-march=rv32imac_zicsr_zifencei", "-mabi=ilp32", "-mcmodel=medany"]
    common = [*arch, "-Os", "-g", "-ffunction-sections", "-fdata-sections", "-fno-common",
              "-fno-strict-aliasing", *[f"-I{path}" for path in includes]]
    if args.usb_id:
        vid, pid = args.usb_id.split(":")
        common += [f"-DPROBE_USB_VID=0x{vid}", f"-DPROBE_USB_PID=0x{pid}"]

    objects = []
    for source in sources:
        obj = OUT / (source.stem + ".o")
        flags = ["-std=gnu11"] if source.suffix == ".c" else []
        if source.parent == FIRMWARE:
            flags += ["-Wall", "-Wextra", "-Werror"]
        subprocess.run([str(gcc), *common, *flags, "-c", str(source), "-o", str(obj)], check=True)
        objects.append(str(obj))

    elf = OUT / "ch32x035-daplink.elf"
    subprocess.run([str(gcc), *arch, "-nostartfiles", "-T", str(bsp / "linker/ch32x035.ld"),
                    "-Wl,--gc-sections,--print-memory-usage,-Map=build/ch32x035-daplink.map",
                    *objects, "-o", str(elf)], check=True, cwd=ROOT)
    subprocess.run([str(tool("size")), str(elf)], check=True)
    subprocess.run([str(tool("objcopy")), "-O", "binary", str(elf), str(elf.with_suffix(".bin"))], check=True)
    subprocess.run([str(tool("objcopy")), "-O", "ihex", "--change-addresses", "0x08000000",
                    str(elf), str(elf.with_suffix(".hex"))], check=True)


if __name__ == "__main__":
    main()
