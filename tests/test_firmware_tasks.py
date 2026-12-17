import sys
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import firmware_tasks


class GenerationTests(unittest.TestCase):
    def test_generation_and_check_use_the_same_complete_plan(self):
        write = firmware_tasks.generators(Path("/source"), Path("/python"), False)
        check = firmware_tasks.generators(Path("/source"), Path("/python"), True)
        self.assertEqual(check, [command + ["--check"] for command in write])
        scripts = {Path(command[1]).name for command in write}
        self.assertTrue({"lang_pack.py", "glyph_pack.py", "font_build.py", "fold_table.py",
                         "audio_resample_table.py", "replay_gain_table.py", "wma_tables.py"} <= scripts)
        self.assertTrue(any("--export-catalogue" in command for command in write))

    def test_check_runs_every_generator_and_reports_all_failures(self):
        with mock.patch.object(firmware_tasks.subprocess, "run") as run:
            run.side_effect = [mock.Mock(returncode=1), mock.Mock(returncode=0)]
            with mock.patch.object(firmware_tasks, "generators", return_value=[["python", "a"], ["python", "b"]]):
                with self.assertRaisesRegex(ValueError, "firmware.py regen"):
                    firmware_tasks.regenerate(Path("/source"), {}, Path("/python"), True)
        self.assertEqual(run.call_count, 2)


class SizeTests(unittest.TestCase):
    def test_floor_is_enforced_even_when_the_image_fits(self):
        self.assertFalse(firmware_tasks.size_report.Budget("release", "resident code", 95, 100, 8).ok)
        self.assertTrue(firmware_tasks.size_report.Budget("release", "resident code", 92, 100, 8).ok)

    def test_slot_overflow_is_rejected(self):
        self.assertFalse(firmware_tasks.size_report.Budget("device", "extension", 101, 100).ok)

    def test_size_table_checks_every_row_before_returning_failure(self):
        rows = [firmware_tasks.size_report.Budget("release", "resident code", 95, 100, 8),
                firmware_tasks.size_report.Budget("device", "module extension", 90, 100)]
        with mock.patch.object(firmware_tasks, "size_rows", side_effect=[[rows[0]], [rows[1]]]):
            with mock.patch.object(firmware_tasks.size_report, "budget_table", return_value=["table"]) as table:
                with mock.patch("builtins.print"):
                    with self.assertRaisesRegex(ValueError, "floor or slot"):
                        firmware_tasks.print_sizes(Path("/source"))
        self.assertEqual(table.call_args.args[0], rows)


    def test_failed_link_reports_map_without_elf(self):
        with tempfile.TemporaryDirectory() as temp:
            source = Path(temp)
            directory = source / "build/device/platform/device"
            directory.mkdir(parents=True)
            (directory / "echo_device.map").write_text(
                "Memory Configuration\nCODE_RAM 0x1000 0x100 xr\n"
                "Linker script and memory map\n.code 0x1000 0x120\n"
                " .text.smaller 0x1000 0x20 small.o\n"
                " .text.larger 0x1020 0x100 large.o\n")
            (directory / "echo_device.elf").touch()
            with mock.patch.object(firmware_tasks.shutil, "which", return_value="nm"), \
                    mock.patch.object(firmware_tasks.size_report, "run_nm") as nm, \
                    mock.patch("builtins.print") as output:
                firmware_tasks.print_resident_map(source, "device", {}, linked=False)
            nm.assert_not_called()
            message = "\n".join(str(call.args[0]) for call in output.call_args_list)
            self.assertIn("OVER BY 32", message)
            self.assertLess(message.index("larger"), message.index("smaller"))

    def test_missing_map_is_nonfatal(self):
        with tempfile.TemporaryDirectory() as temp, mock.patch("builtins.print") as output:
            firmware_tasks.print_resident_map(Path(temp), "device", {}, linked=False)
        self.assertIn("no resident linker map", output.call_args.args[0])

    def test_build_failure_is_not_suppressed_by_diagnostics(self):
        import firmware

        with mock.patch.object(sys, "argv", ["firmware.py", "sizes"]), \
                mock.patch.object(firmware, "environment", return_value=({}, Path("/python"))), \
                mock.patch.object(firmware, "configure"), \
                mock.patch.object(firmware, "compile_targets", side_effect=subprocess.CalledProcessError(1, "cmake")), \
                mock.patch.object(firmware_tasks, "print_resident_map") as report, \
                mock.patch.object(firmware_tasks, "print_sizes") as budgets:
            with self.assertRaises(subprocess.CalledProcessError):
                firmware.main()
        report.assert_called_once_with(firmware.SOURCE, "release", {}, linked=False)
        budgets.assert_not_called()


class CliTests(unittest.TestCase):
    def test_new_commands_accept_their_own_flags(self):
        import firmware

        for action, flag in (("regen", "--check"), ("sizes", "--existing"),
                             ("install-device", "--dry-run"), ("install-device", "--owner-approved")):
            with mock.patch.object(sys, "argv", ["firmware.py", action, flag, "--jobs", "2"]):
                _, args = firmware.arguments()
                self.assertEqual(args.action, action)

    def test_new_flags_are_rejected_when_they_would_be_ignored(self):
        import firmware

        for flag in ("--check", "--existing", "--dry-run", "--owner-approved"):
            with mock.patch.object(sys, "argv", ["firmware.py", "build", flag]):
                with mock.patch("sys.stderr"), self.assertRaises(SystemExit):
                    firmware.arguments()


if __name__ == "__main__":
    unittest.main()
