import shutil
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "firmware/tools"))
import size_report


def generators(source, python, check=False):
    style = ["--style", source / ".clang-format"]
    specifications = [
        ("lang_pack", ["--sources", source / "src/core", *style]),
        ("lang_pack", ["--export-catalogue", source.parent / "site/language-catalog.js"]),
        ("font_build", ["--config", source / "assets/fonts/fonts.json", "--output", source / "src/fonts", *style]),
        ("glyph_pack", ["--config", source / "assets/fonts/glyph_pack.json", "--output", source / "src/fonts/packs"]),
        ("fold_table", ["--output", source / "src/library", *style]),
        ("dsd_filter", ["--output", source / "platform/device/logic/dsd_filter_table.h", *style]),
        ("audio_resample_table", ["--output", source / "platform/device/logic/audio_resample_table.h", *style]),
        ("wma_tables", ["--output", source / "third_party/rockbox_wma/port/wma_windows.h", *style]),
        ("replay_gain_table", ["--output", source / "src/library/replay_gain_table.h", *style]),
    ]
    return [[str(python), str(source / "tools" / f"{name}.py"), *map(str, arguments),
             *(["--check"] if check else [])] for name, arguments in specifications]


def regenerate(source, env, python, check=False):
    failures = []
    for command in generators(source, python, check):
        print("+", " ".join(command), flush=True)
        if subprocess.run(command, cwd=source, env=env, check=False).returncode:
            failures.append(Path(command[1]).name)
    if failures:
        raise ValueError(f"Generators failed: {', '.join(failures)}; run python3 tools/firmware.py regen")


def size_rows(build, preset):
    return size_report.budget_rows(build, preset)


def print_sizes(source):
    rows = [row for preset in size_report.BUDGET_PRESETS for row in size_rows(source / "build" / preset, preset)]
    print("\n".join(size_report.budget_table(rows)))
    if any(not row.ok for row in rows):
        raise ValueError("Firmware size floor or slot limit violated")


def print_resident_map(source, preset, env, linked):
    """Report linked code even when the linker cannot produce an ELF."""
    directory = source / "build" / preset / "platform/device"
    path = directory / "echo_device.map"
    try:
        if not path.is_file():
            print(f"{preset}: no resident linker map was produced", flush=True)
            return
        text = path.read_text(encoding="utf-8", errors="replace")
        pieces = size_report.in_sections(size_report.parse_map(text), size_report.CODE_SECTIONS)
        if not pieces:
            print(f"{preset}: resident linker map has no placed code sections", flush=True)
            return
        nm = shutil.which("arm-none-eabi-nm", path=env.get("PATH"))
        names = (size_report.parse_nm(size_report.run_nm(directory / "echo_device.elf", nm))
                 if linked and nm else {})
        regions = size_report.memory_regions(text)
        used = size_report.output_sizes(text).get(".code")
        if used is not None and size_report.CODE_REGION in regions:
            limit = regions[size_report.CODE_REGION][1]
            print(f"{preset}: " + size_report.limit_line("resident code", used, limit), flush=True)
        biggest = sorted((piece for piece in pieces if piece.section != size_report.FILL),
                         key=lambda piece: (-piece.size, piece.address))[:150]
        rows = [(size_report.symbol_name(piece), f"{piece.size:,}",
                 size_report.attribute(piece, names)) for piece in biggest]
        print(f"{preset}: largest resident functions and tables (linker map)", flush=True)
        print("\n".join(size_report.format_table(rows, ("symbol", "bytes", "object"))), flush=True)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"{preset}: resident map diagnostics unavailable: {error}", flush=True)
