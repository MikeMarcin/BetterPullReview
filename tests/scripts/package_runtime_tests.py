#!/usr/bin/env python3
"""Closed-data tests for package selection and fail-closed evidence generation."""
import base64
import importlib.util
import io
import json
from pathlib import Path
import re
import shutil
import sys
import subprocess
import tarfile
import unittest
from unittest.mock import patch
import xml.etree.ElementTree as ET
import zipfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
from contained_temporary_support import ContainedTemporaryDirectory
from skip_report import SkipReportingTestRunner

spec = importlib.util.spec_from_file_location("package_runtime", ROOT / "packaging/package_runtime.py")
runtime = importlib.util.module_from_spec(spec)
spec.loader.exec_module(runtime)


class PackageRuntimeTests(unittest.TestCase):
    def test_standalone_cli_inventory_and_source_asset_are_distinct(self):
        info = {"platform": "Darwin", "version": "0.3.2", "layout": "tour-cli"}
        names = {item["name"] for item in runtime.components(info)}
        self.assertIn("mimalloc", names)
        self.assertIn("git-xdiff", names)
        self.assertNotIn("QtSvg", names)
        self.assertNotIn("KSyntaxHighlighting", names)
        self.assertNotIn("LibArchive", names)
        self.assertIn("mimalloc/LICENSE", runtime.notice_files(info))
        self.assertNotIn("gemoji/LICENSE", runtime.notice_files(info))
        self.assertEqual(runtime.source_asset_name(info), "Source-BetterPullReview-0.3.2-macos-universal-tour-cli-corresponding-source.zip")
        self.assertEqual(runtime.legal_root(Path("/payload"), info), Path("/payload/ThirdParty"))

    def test_windows_desktop_app_opens_no_console(self):
        # [[BPR-1789]]. The desktop app is a windowed program; `bpr` stays a console one.
        cmake = (ROOT / "src/app/CMakeLists.txt").read_text()
        self.assertIn("set_target_properties(app_better_pull_review PROPERTIES WIN32_EXECUTABLE TRUE)", cmake)
        self.assertIn('target_link_options(app_better_pull_review PRIVATE "/ENTRY:mainCRTStartup")', cmake)
        self.assertNotIn("set_target_properties(app_bpr PROPERTIES WIN32_EXECUTABLE", cmake)

    def test_windows_dual_scope_uses_the_actual_cpack_template(self):
        # Exercise the template used by package generation, not a copied fixture.
        with ContainedTemporaryDirectory() as directory:
            root = Path(directory)
            output = root / "WIX.template.in"
            script = root / "configure.cmake"
            helper = (ROOT / "packaging/windows/Installer.cmake").as_posix()
            script.write_text(f'include("{helper}")\nbpr_configure_windows_installer_template("{output.as_posix()}")\n')
            subprocess.run(["cmake", "-P", str(script)], check=True, capture_output=True, text=True)
            template = output.read_text()
            self.assertIn('Scope="perUserOrMachine"', template)
            self.assertNotIn('Scope="$(var.CPACK_WIX_INSTALL_SCOPE)"', template)
            self.assertIn('InstallerVersion="500"', template)
            self.assertIn('<MajorUpgrade', template)
            # An upstream template shape change must refuse, not silently ship
            # an everyone-only package. This is a negative control of the seam.
            fake_modules = root / "changed-cmake/Modules/Internal/CPack"
            fake_modules.mkdir(parents=True)
            (fake_modules / "WIX.template.in").write_text('<Package Scope="perMachine"/>')
            script.write_text(f'include("{helper}")\nset(CMAKE_ROOT "{(root / "changed-cmake").as_posix()}")\nbpr_configure_windows_installer_template("{output.as_posix()}")\n')
            refused = subprocess.run(["cmake", "-P", str(script)], capture_output=True, text=True)
            self.assertNotEqual(refused.returncode, 0)
            self.assertIn("review dual-context package scope", refused.stderr)

    @unittest.skipUnless(sys.platform == "win32", "native Windows CPack/WiX authoring check")
    def test_windows_dual_scope_compiles_and_passes_ice105(self):
        # Compile the production settings and patch with an inert payload. This
        # catches WiX symbol/schema failures without building or installing BPR.
        for tool in ("cmake", "cpack", "wix"):
            if not shutil.which(tool):
                self.skipTest(f"native installer authoring requires {tool}")
        version = subprocess.run(["wix", "--version"], check=True, capture_output=True, text=True)
        self.assertRegex(version.stdout, r"^5\.0\.2[+\s]")
        config = (ROOT / "packaging/Install.cmake").read_text()
        start = config.index("set(CPACK_PACKAGE_NAME BetterPullReview)")
        end = config.index("\nelse()", start)
        with ContainedTemporaryDirectory() as directory:
            root = Path(directory)
            payload = root / "payload"
            payload.mkdir()
            (payload / "better_pull_review.exe").write_text("Inert installer authoring fixture; not an application.\n")
            script = root / "configure.cmake"
            script.write_text(
                f'set(PROJECT_SOURCE_DIR "{ROOT.as_posix()}")\n'
                'set(PROJECT_VERSION 0.5.0)\nset(BPR_VENDOR_NAME GameCoreTech)\n'
                'set(PROJECT_HOMEPAGE_URL https://github.com/MikeMarcin/BetterPullReview)\n'
                'set(BPR_RELEASE_MSI_VERSION 0.5.0)\nset(BPR_RELEASE_ASSET_VERSION 0.5.0)\n'
                'set(CPACK_INSTALL_CMAKE_PROJECTS "")\n'
                f'set(CPACK_INSTALLED_DIRECTORIES "{payload.as_posix()};.")\n'
                + config[start:end] + '\nendif()\ninclude(CPack)\n')

            def run(*args):
                result = subprocess.run(args, cwd=root, capture_output=True, text=True, timeout=60)
                logs = "" if result.returncode == 0 else "\n".join(
                    log.read_text() for log in root.rglob("wix.log"))
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr + logs)
                return result.stdout

            run("cmake", "-P", str(script))
            run("cpack", "--config", str(root / "CPackConfig.cmake"), "-B", str(root / "output"))
            msi = root / "output/BetterPullReview-0.5.0-windows-x64.msi"
            run("wix", "msi", "validate", "-ice", "ICE105", str(msi))
            path = base64.b64encode(str(msi).encode()).decode()
            query = """$ErrorActionPreference='Stop'
$path=[Text.Encoding]::UTF8.GetString([Convert]::FromBase64String('PATH'))
$installer=New-Object -ComObject WindowsInstaller.Installer
$db=$installer.OpenDatabase($path,0)
$tables=@{}
$counts=@{Property=2;Registry=6;InstallUISequence=3;InstallExecuteSequence=3;CustomAction=4}
foreach($table in $counts.Keys){
  $view=$db.OpenView('SELECT * FROM `'+$table+'`');$view.Execute();$rows=@()
  while($row=$view.Fetch()){
    $values=@();for($i=1;$i -le $counts[$table];$i++){$values+=@($row.StringData($i))}
    $rows+=,@($values)
    [void][Runtime.InteropServices.Marshal]::FinalReleaseComObject($row)
  }
  $tables[$table]=$rows;$view.Close()
  [void][Runtime.InteropServices.Marshal]::FinalReleaseComObject($view)
}
$summary=$db.SummaryInformation(0)
$tables['summary']=@{installer_version=$summary.Property(14);word_count=$summary.Property(15)}
foreach($object in @($summary,$db,$installer)){[void][Runtime.InteropServices.Marshal]::FinalReleaseComObject($object)}
$tables | ConvertTo-Json -Depth 10 -Compress
""".replace("PATH", path)
            encoded = base64.b64encode(query.encode("utf-16le")).decode()
            tables = json.loads(run("powershell.exe", "-NoProfile", "-NonInteractive", "-EncodedCommand", encoded))
            properties = dict(tables["Property"])
            self.assertEqual((properties["ALLUSERS"], properties["MSIINSTALLPERUSER"]), ("2", "1"))
            self.assertIn("INSTALL_ROOT", properties["SecureCustomProperties"].split(";"))
            self.assertEqual(tables["summary"]["installer_version"], 500)
            self.assertFalse(tables["summary"]["word_count"] & 8)  # Everyone may elevate.
            self.assertEqual({row[1] for row in tables["Registry"]}, {"-1"})  # HKMU
            for name in ("InstallUISequence", "InstallExecuteSequence"):
                sequence = {row[0]: int(row[2]) for row in tables[name]}
                self.assertLess(sequence["AppSearch"], sequence["BprRestoreUserRoot"])
                self.assertLess(sequence["BprRestoreUserRoot"], sequence["FindRelatedProducts"])
                self.assertLess(sequence["FindRelatedProducts"], sequence["CostInitialize"])
            ui_sequence = {row[0]: int(row[2]) for row in tables["InstallUISequence"]}
            self.assertLess(ui_sequence["BprInstallScopeDlg"], ui_sequence["CostInitialize"])
            actions = {row[0]: int(row[1]) for row in tables["CustomAction"]}
            self.assertTrue(actions["BprRestoreUserRoot"] & 256)  # First sequence only.

    def test_windows_scope_is_chosen_before_costing_and_both_choices_are_visible(self):
        product = ET.parse(ROOT / "packaging/windows/InstallRoot.xml").getroot().find("./CPackWiXFragment[@Id='#PRODUCT']")
        scope = product.find("./Property[@Id='BPR_INSTALL_SCOPE']")
        self.assertEqual(scope.get("Value"), "user")
        show = product.find("./InstallUISequence/Show")
        self.assertEqual(show.get("Before"), "CostInitialize")
        self.assertEqual(show.get("Condition"), "NOT Installed AND NOT BPR_MACHINE_INSTALL_ROOT AND NOT BPR_USER_INSTALL_ROOT")
        dialog = product.find("./UI/Dialog[@Id='BprInstallScopeDlg']")
        choices = dialog.findall("./Control/RadioButtonGroup/RadioButton")
        self.assertEqual({item.get("Value") for item in choices}, {"user", "machine"})
        # No Privileged visibility rule may hide Everyone from a standard user.
        radio = dialog.find("./Control[@Id='Scope']")
        self.assertIsNone(radio.get("ShowCondition"))
        self.assertIsNone(radio.get("Hidden"))
        events = dialog.findall("./Control[@Id='Next']/Publish")
        self.assertEqual([(e.get("Property"), e.get("Value")) for e in events[:3]],
                         [("ALLUSERS", "2"), ("MSIINSTALLPERUSER", "1"), ("MSIINSTALLPERUSER", "{}")])
        self.assertEqual(events[1].get("Condition"), 'BPR_INSTALL_SCOPE="user"')
        self.assertEqual(events[2].get("Condition"), 'BPR_INSTALL_SCOPE="machine"')
        self.assertEqual((events[-1].get("Event"), events[-1].get("Value")), ("EndDialog", "Return"))

    def test_windows_existing_context_precedes_upgrade_search_and_registry_follows_it(self):
        config = (ROOT / "packaging/Install.cmake").read_text()
        self.assertIn('set(CPACK_WIX_ROOT_FOLDER_ID ProgramFiles64Folder)', config)
        self.assertIn('set(CPACK_PACKAGE_INSTALL_DIRECTORY "BetterPullReview")', config)
        self.assertNotIn('set(CPACK_PACKAGE_EXECUTABLES', config)
        tree = ET.parse(ROOT / "packaging/windows/InstallRoot.xml").getroot()
        product = tree.find("./CPackWiXFragment[@Id='#PRODUCT']")
        for scope, hive in (("MACHINE", "HKLM"), ("USER", "HKCU")):
            prop = product.find(f"./Property[@Id='BPR_{scope}_INSTALL_ROOT']")
            self.assertEqual(prop.get("Secure"), "yes")
            search = prop.find("RegistrySearch")
            self.assertEqual((search.get("Root"), search.get("Bitness")), (hive, "always64"))
        actions = {a.get("Action"): a for a in product.findall("SetProperty") if a.get("Action")}
        chain = ["BprPreserveMachineScope", "BprPreserveUserScope", "BprPreserveMachineContext",
                 "BprPreserveUserContext", "BprRestoreMachineRoot", "BprRestoreUserRoot"]
        previous = "AppSearch"
        for name in chain:
            self.assertEqual(actions[name].get("After"), previous)
            self.assertEqual(actions[name].get("Sequence"), "first")
            previous = name
        for name, expected in (("BprPreserveMachineScope", "1"), ("BprPreserveUserScope", "2"),
                               ("BprPreserveMachineContext", ""), ("BprPreserveUserContext", "1"),
                               ("BprRestoreMachineRoot", "[BPR_MACHINE_INSTALL_ROOT]"),
                               ("BprRestoreUserRoot", "[BPR_USER_INSTALL_ROOT]")):
            self.assertEqual(actions[name].get("Value"), expected)
        for sequence in ("InstallUISequence", "InstallExecuteSequence"):
            self.assertEqual(product.find(f"./{sequence}/FindRelatedProducts").get("After"), previous)
        self.assertIn("BPR_MACHINE_INSTALL_ROOT AND BPR_USER_INSTALL_ROOT", product.find("Launch").get("Condition"))
        self.assertIn("uninstall and reinstall", product.find("Launch").get("Message"))
        for stored in tree.findall(".//RegistryValue"):
            self.assertEqual(stored.get("Root"), "HKMU")
        shortcut = product.find(".//Shortcut")
        self.assertEqual(shortcut.get("Target"), "[INSTALL_ROOT]better_pull_review.exe")
        self.assertIsNotNone(tree.find("./CPackWiXFragment[@Id='#PRODUCTFEATURE']/ComponentRef[@Id='BprStartMenu']"))

    def test_declared_sources_are_closed_and_pinned(self):
        items = runtime.components({"platform": "Darwin"})
        self.assertEqual({item["name"] for item in items}, {"QtBase", "QtSvg", "QtImageFormats", "KSyntaxHighlighting", "SQLite", "Quill", "Glaze", "JetBrains-Mono-NL", "LibArchive", "RE2", "Abseil", "zlib", "utf8proc", "gemoji", "fmt", "sha1collisiondetection", "hacl-star", "aws-lc", "rapidfuzz-cpp", "dtl", "git-xdiff", "extra-cmake-modules", "mimalloc"})
        for item in items:
            self.assertTrue(item["url"].startswith("https://"))
            self.assertRegex(item.get("sha256", item.get("sha3_256")), r"^[0-9a-f]{64}$")
        self.assertNotIn("LibArchive", {item["name"] for item in runtime.components({"platform": "Windows"})})
        for system, expected_count in (("Darwin", 38), ("Windows", 28), ("Linux", 41)):
            with self.subTest(system=system):
                self.assertEqual(len(runtime.source_entries(runtime.components({"platform": system}))), expected_count)

    def test_quill_upstream_source_and_notices_ship_on_every_platform(self):
        digest = "a08b93bafc7e712b28eb47e4a1ed9b60fc01ac7fad3ce269f1f100560a506a85"
        expected = {"Quill-13.1.0.tar.gz": ("sha256", digest)}
        for system in ("Darwin", "Windows", "Linux"):
            with self.subTest(system=system):
                info = {"platform": system}
                entries = runtime.source_entries(runtime.components(info))
                self.assertEqual({name: identity for name, identity in entries.items() if name.startswith("Quill-")}, expected)
                notices = {name for name in runtime.notice_files(info) if name.startswith("quill/")}
                self.assertEqual(notices, {"quill/LICENSE", "quill/FMT-LICENSE"})

    def test_aws_lc_ships_its_nine_pinned_files_where_it_is_compiled(self):
        # RFC-BPR-0080 r6. The upstream archive is 160 MB; the source asset
        # carries the files the provider compiles, each at the provider's pin.
        item = next(entry for entry in runtime.components({"platform": "Darwin"}) if entry["name"] == "aws-lc")
        provider = (ROOT / "cmake/BprAwsLcSha256Provider.cmake").read_text(encoding="utf-8")
        pins = {f'"{entry["sha256"]}|{entry["path"]}"' for entry in item["sourceFiles"]}
        self.assertEqual(len(pins), 9)
        self.assertEqual(pins, set(re.findall(r'"[0-9a-f]{64}\|[^"]+"', provider)))
        revision = item["url"].rpartition("/")[2]
        self.assertIn(revision, provider)
        self.assertEqual(item["sourceFilesRoot"], f"https://raw.githubusercontent.com/aws/aws-lc/{revision}/")
        licence = next(entry for entry in item["sourceFiles"] if entry["path"] == "LICENSE")
        self.assertEqual(runtime.digest(ROOT / "third_party/aws-lc/LICENSE"), licence["sha256"])
        for system in ("Darwin", "Linux"):
            entries = runtime.source_entries(runtime.components({"platform": system}))
            self.assertEqual(sum(name.startswith("aws-lc-5.19.0/") for name in entries), 9)
            self.assertNotIn("aws-lc-5.19.0.tar.gz", entries)
            self.assertIn("aws-lc/LICENSE", runtime.notice_files({"platform": system}))
        self.assertFalse(any(name.startswith("aws-lc") for name in runtime.source_entries(runtime.components({"platform": "Windows"}))))
        self.assertNotIn("aws-lc/LICENSE", runtime.notice_files({"platform": "Windows"}))

    def test_source_files_are_checked_and_confined(self):
        with ContainedTemporaryDirectory() as directory:
            build = Path(directory)
            cached = build / "release-sources/Example-1/a/b.S"
            cached.parent.mkdir(parents=True)
            cached.write_bytes(b"source")
            item = {"name": "Example", "version": "1", "url": "https://example.invalid/a.tar.gz", "sha256": "0" * 64,
                    "sourceFilesRoot": "https://example.invalid/", "sourceFiles": [{"path": "a/b.S", "sha256": runtime.digest(cached)}]}
            with patch.object(runtime, "components", return_value=[item]), patch.object(runtime.urllib.request, "urlopen") as network:
                self.assertEqual(runtime.source_archives(build, {}), {})
                self.assertEqual(runtime.source_files(build, {}), {"Example-1/a/b.S": cached})
                cached.write_bytes(b"tampered")
                with self.assertRaisesRegex(ValueError, "digest mismatch"):
                    runtime.source_files(build, {})
                item["sourceFiles"][0]["path"] = "../b.S"
                with self.assertRaisesRegex(ValueError, "unsafe source file path"):
                    runtime.source_files(build, {})
                network.assert_not_called()

    def test_mimalloc_source_and_notice_match_provider(self):
        import hashlib
        item = next(entry for entry in runtime.components({"platform": "Darwin"}) if entry["name"] == "mimalloc")
        self.assertEqual((item["version"], item["license"]), ("3.5.3", "MIT"))
        provider = (ROOT / "cmake/BprMimallocProvider.cmake").read_text()
        self.assertIn(item["url"], provider)
        self.assertIn(item["sha256"], provider)
        self.assertIn("mimalloc/LICENSE", runtime.NOTICE_FILES)
        self.assertIn(hashlib.sha256((ROOT / "third_party/mimalloc/LICENSE").read_bytes()).hexdigest(), provider)
        with ContainedTemporaryDirectory() as directory:
            root = Path(directory)
            xdiff = root / "Contents/Frameworks/libbpr_xdiff.dylib"
            xdiff.parent.mkdir(parents=True)
            xdiff.touch()
            with self.assertRaisesRegex(ValueError, "private shared library missing: libmimalloc.3.dylib"):
                runtime.private_libraries(root, "Darwin")
            allocator = xdiff.with_name("libmimalloc.3.dylib")
            allocator.symlink_to(xdiff.name)
            with self.assertRaisesRegex(ValueError, "private shared library missing: libmimalloc.3.dylib"):
                runtime.private_libraries(root, "Darwin")
            allocator.unlink()
            allocator.touch()
            self.assertEqual(len(runtime.private_libraries(root, "Darwin")), 2)

    def test_bundled_code_font_is_pinned_noticed_and_inventoried(self):
        # [[BPR-1270]]. One archive identity in the provider, the release
        # manifest and the provenance; every retained licence text in the
        # notices both the producer and the security check use.
        import hashlib, re
        item = next(entry for entry in runtime.components({"platform": "Linux"}) if entry["name"] == "JetBrains-Mono-NL")
        self.assertEqual(item["url"], "https://github.com/JetBrains/JetBrainsMono/releases/download/v2.304/JetBrainsMono-2.304.zip")
        self.assertEqual((item["version"], item["license"]), ("2.304", "OFL-1.1"))
        provider = (ROOT / "cmake/BprCodeFontProvider.cmake").read_text(encoding="utf-8")
        self.assertIn(f'set(digest "{item["sha256"]}")', provider)
        self.assertIn('JetBrains/JetBrainsMono/releases/download/v${BPR_CODE_FONT_VERSION}/JetBrainsMono-${BPR_CODE_FONT_VERSION}.zip', provider)
        self.assertIn('set(BPR_CODE_FONT_VERSION "2.304")', provider)
        self.assertIn("BPR_DEPENDENCY_OFFLINE", provider)
        for system in ("Darwin", "Windows", "Linux"):
            self.assertIn(item, runtime.components({"platform": system}))
        # The plain font replaced the Nerd Fonts build: nothing of that remains.
        self.assertNotIn("nerd", (ROOT / "packaging/dependencies.json").read_text(encoding="utf-8").lower())
        self.assertFalse(any("nerd" in name.lower() for name in runtime.NOTICE_FILES))
        self.assertFalse((ROOT / "third_party/jetbrains-mono-nerd-font").exists())
        retained = ROOT / "third_party/jetbrains-mono"
        provenance = (retained / "PROVENANCE.md").read_text(encoding="utf-8")
        self.assertIn(item["sha256"], provenance)
        files = sorted(path.relative_to(ROOT / "third_party").as_posix() for path in retained.rglob("*")
                       if path.is_file() and path.name != "PROVENANCE.md")
        font_notices = sorted(name for name in runtime.NOTICE_FILES if name.startswith("jetbrains-mono/"))
        self.assertEqual(files, font_notices, "every retained font licence text is a notice, and no notice is missing")
        for name in font_notices:
            data = (ROOT / "third_party" / name).read_bytes()
            self.assertIn(hashlib.sha256(data).hexdigest(), provenance, name)
        for face in re.findall(r'"(JetBrainsMonoNL-[A-Za-z]+\.ttf)\|([0-9a-f]{64})"', provider):
            self.assertIn(f"| {face[0]} | ", provenance)
            self.assertIn(face[1], provenance)
        self.assertEqual(len(re.findall(r'"JetBrainsMonoNL-[A-Za-z]+\.ttf\|', provider)), 4)
        security = (ROOT / "scripts/verify_release_security.py").read_text(encoding="utf-8")
        self.assertIn("package.runtime.notice_files(info)", security)

    def test_xdiff_ships_as_its_own_noticed_replaceable_shared_library(self):
        # [[BPR-1485]]. The owner accepted LGPL xdiff only as its own
        # dynamically linked shared library, as Qt is (RFC-BPR-0082 Q1): one
        # archive identity in the provider, the release manifest and the
        # provenance; every retained licence text noticed; the first-party
        # build inputs pinned as corresponding source; the library installed
        # and required where the application loads it.
        import hashlib, re
        item = next(entry for entry in runtime.components({"platform": "Linux"}) if entry["name"] == "git-xdiff")
        for system in ("Darwin", "Windows", "Linux"):
            self.assertIn(item, runtime.components({"platform": system}))
        self.assertEqual((item["version"], item["license"]), ("2.56.0", "LGPL-2.1-or-later AND BSD-3-Clause"))
        self.assertTrue(item["linkage"].startswith("dynamic: its own separately replaceable shared library"))
        self.assertIn("never static", item["linkage"])
        self.assertEqual(runtime.upstream_source_name(item), "git-xdiff-2.56.0.tar.xz")
        provider = (ROOT / "cmake/BprXdiffProvider.cmake").read_text(encoding="utf-8")
        self.assertIn(f'set(digest "{item["sha256"]}")', provider)
        self.assertIn(item["url"], provider)
        self.assertIn("add_library(better_pull_review_xdiff SHARED", provider)
        self.assertIn("BPR_DEPENDENCY_OFFLINE", provider)
        retained = ROOT / "third_party/git-xdiff"
        provenance = (retained / "PROVENANCE.md").read_text(encoding="utf-8")
        self.assertIn(item["sha256"], provenance)
        self.assertIn("8489656", provenance)
        self.assertIn("8489656", provider)
        notices = [name for name in runtime.NOTICE_FILES if name.startswith("git-xdiff/")]
        self.assertEqual(notices, ["git-xdiff/NOTICE", "git-xdiff/LGPL-2.1", "git-xdiff/xhistogram-EDL-1.0.txt"])
        for name in notices[1:]:
            self.assertIn(hashlib.sha256((ROOT / "third_party" / name).read_bytes()).hexdigest(), provenance, name)
        notice = (retained / "NOTICE").read_text(encoding="utf-8")
        for path in runtime.PRIVATE_LIBRARIES.values():
            self.assertIn(Path(path[0]).name, notice)
        self.assertIn("SPDX-License-Identifier: LGPL-2.1-or-later", notice)
        self.assertIn("SPDX-License-Identifier: BSD-3-Clause", notice)
        # Every first-party build input is pinned by its exact bytes, and every
        # retained file beside the record is either a notice or a build input.
        inputs = {entry["path"]: entry["sha256"] for entry in item["buildInputs"]}
        self.assertEqual(set(inputs), {"third_party/git-xdiff/git-compat-util.h", "third_party/git-xdiff/bpr-xdiff-regex.h",
                                       "cmake/BprXdiffProvider.cmake", "cmake/Hardening.cmake",
                                       "third_party/git-xdiff/rebuild/CMakeLists.txt", "third_party/git-xdiff/rebuild/README.md", "LICENSE"})
        for path, value in inputs.items():
            self.assertEqual(hashlib.sha256((ROOT / path).read_bytes()).hexdigest(), value,
                             f"{path} changed: update its buildInputs digest in packaging/dependencies.json")
        files = {path.relative_to(ROOT).as_posix() for path in retained.rglob("*") if path.is_file() and path.name != "PROVENANCE.md"}
        self.assertEqual(files, {"third_party/" + name for name in notices} | {name for name in inputs if name.startswith("third_party/")})
        self.assertEqual(runtime.PRIVATE_LIBRARIES, {"Darwin": ["Contents/Frameworks/libbpr_xdiff.dylib", "Contents/Frameworks/libmimalloc.3.dylib"],
                                                     "Windows": ["bpr_xdiff.dll", "mimalloc.dll", "mimalloc-redirect.dll"], "Linux": ["libbpr_xdiff.so", "libmimalloc.so.3"]})
        self.assertIn("OUTPUT_NAME bpr_xdiff", provider)
        self.assertRegex((ROOT / "packaging/Install.cmake").read_text(encoding="utf-8"), r"install\(TARGETS better_pull_review_xdiff\b")

    def test_source_asset_carries_pinned_build_inputs(self):
        # [[BPR-1485]]. An LGPL library's first-party build files are part of
        # its corresponding source, stored beside its upstream archive.
        with ContainedTemporaryDirectory() as directory:
            build = Path(directory)
            stage = build / "runtime"
            stage.mkdir()
            upstream = build / "Example-1.tar.gz"
            upstream.write_bytes(b"upstream")
            relative = "packaging/DISTRIBUTION.txt"
            declared = [{"name": "Example", "version": "1", "url": "https://example.invalid/source.tar.gz", "sha256": runtime.digest(upstream),
                         "buildInputs": [{"path": relative, "sha256": runtime.digest(ROOT / relative)},
                                         {"path": "LICENSE", "sha256": runtime.digest(ROOT / "LICENSE")}]}]
            info = {"platform": "Linux", "version": "1.2.3"}
            with patch.object(runtime, "components", return_value=declared), patch.object(runtime, "run", return_value="a" * 40):
                provenance = runtime.prepare_source_asset(build, info, stage, {"Example": upstream}, None)
                asset = runtime.source_asset_path(build, info, "a" * 40)
                with zipfile.ZipFile(asset) as archive:
                    self.assertEqual(sorted(archive.namelist()), ["Example-1-build/LICENSE", "Example-1-build/" + relative, "Example-1.tar.gz"])
                    self.assertEqual(archive.read("Example-1-build/" + relative), (ROOT / relative).read_bytes())
                    self.assertEqual(archive.read("Example-1-build/LICENSE"), (ROOT / "LICENSE").read_bytes())
                runtime.verify_source_asset(asset, provenance)
                self.assertEqual(provenance["components"], declared)
                # A changed build input is refused, never shipped silently.
                declared[0]["buildInputs"][0]["sha256"] = "0" * 64
                with self.assertRaisesRegex(ValueError, "corresponding-source-digest-mismatch"):
                    runtime.prepare_source_asset(build, info, stage, {"Example": upstream}, build / "fresh" / asset.name)
                for unsafe in ("../outside.txt", str(ROOT / relative), "packaging/absent.txt"):
                    declared[0]["buildInputs"][0]["path"] = unsafe
                    with self.subTest(unsafe=unsafe), self.assertRaisesRegex(ValueError, "build input missing or unsafe"):
                        runtime.prepare_source_asset(build, info, stage, {"Example": upstream}, build / "unsafe" / asset.name)

    def test_notices_carry_every_retained_text_whole(self):
        with ContainedTemporaryDirectory() as directory:
            build, root = Path(directory) / "build", Path(directory) / "root"
            build.mkdir()
            root.mkdir()
            info = {"platform": "Linux", "version": "1.2.3"}
            provenance = runtime.source_provenance(info, "0" * 40, "1" * 64)
            records = {"packages": [], "files": [], "relationships": [], "upstreamNamespace": "x", "hasExtractedLicensingInfos": []}
            empty = io.BytesIO()
            with tarfile.open(fileobj=empty, mode="w"):
                pass
            archive = Path(directory) / "empty.tar"
            archive.write_bytes(empty.getvalue())
            with patch.object(runtime, "source_archives", return_value={"QtBase": archive, "QtSvg": archive, "QtImageFormats": archive, "KSyntaxHighlighting": archive}), \
                    patch.object(runtime, "prepare_source_asset", return_value=provenance), \
                    patch.object(runtime, "qt_records", return_value=records):
                runtime.notices(build, info, root)
            notices = (root / "ThirdParty/THIRD-PARTY-NOTICES.txt").read_text(encoding="utf-8")
        for name in runtime.NOTICE_FILES:
            self.assertIn((ROOT / "third_party" / name).read_text(encoding="utf-8"), notices, name)
        self.assertIn("SIL OPEN FONT LICENSE Version 1.1", notices)

    def test_windows_runtime_declares_its_resource_bundle(self):
        # [[BPR-0974]]. The bundle is installed before deployment, is not a PE
        # image to inspect, and its absence refuses the runtime.
        self.assertEqual(runtime.RUNTIME_DATA, {"Darwin": [], "Windows": ["better_pull_review.rcc"], "Linux": []})
        config = (ROOT / "packaging/Install.cmake").read_text()
        self.assertLess(config.index("${BPR_QT_RESOURCE_BUNDLE_NAME}"), config.index("install(SCRIPT"))
        with ContainedTemporaryDirectory() as directory:
            root = Path(directory)
            for system in ("Darwin", "Linux"):
                self.assertEqual(runtime.runtime_data(root, system), set())
            with self.assertRaisesRegex(ValueError, "declared runtime data missing: better_pull_review.rcc"):
                runtime.runtime_data(root, "Windows")
            (root / "better_pull_review.rcc").mkdir()
            with self.assertRaisesRegex(ValueError, "declared runtime data missing"):
                runtime.runtime_data(root, "Windows")
            (root / "better_pull_review.rcc").rmdir()
            (root / "better_pull_review.rcc").write_bytes(b"qres")
            self.assertEqual(runtime.runtime_data(root, "Windows"), {root / "better_pull_review.rcc"})

    def test_runtime_module_allowlist(self):
        for name in ("Qt6Core.dll", "libQt6Network.so.6", "libQt6XcbQpa.so.6.12.0"):
            self.assertTrue(runtime.qt_library(name))
        for name in ("Qt6Cored.dll", "Qt6WebEngineCore.dll", "libQt6Sql.so.6", "libQt6Qml.so.6", "Qt6Gui.dll.bak"):
            self.assertFalse(runtime.qt_library(name))

    def test_linux_icu_source_binary_and_notice_contract_is_platform_scoped(self):
        import hashlib
        components = runtime.components({"platform": "Linux"})
        item = next(v for v in components if v["name"] == "ICU")
        self.assertEqual(item["version"], "73.2")
        self.assertEqual(item["sha256"], "818a80712ed3caacd9b652305e01afc7fa167e6f2e94996da44b90c2ab604ce1")
        qt_version = next(v["version"] for v in components if v["name"] == "QtBase")
        self.assertEqual(item["qtRuntime"]["qtVersion"], qt_version)
        self.assertEqual(set(item["qtRuntime"]["files"]), {"libicudata.so.73", "libicuuc.so.73", "libicui18n.so.73"})
        self.assertEqual({entry["path"] for entry in item["buildInputs"]},
                         {"packaging/linux_icu.py", "third_party/icu/rebuild/README.md", "LICENSE"})
        for entry in item["buildInputs"]:
            self.assertEqual(runtime.digest(ROOT / entry["path"]), entry["sha256"])
        linux_entries = runtime.source_entries(components)
        expected_icu = {"ICU-73.2.tar.gz": ("sha256", item["sha256"])}
        for entry in item["buildInputs"]:
            expected_icu[f"ICU-73.2-build/{entry['path']}"] = ("sha256", entry["sha256"])
        self.assertEqual({name: digest for name, digest in linux_entries.items() if name.startswith("ICU-")}, expected_icu)
        notice = ROOT / "third_party/icu/LICENSE"
        self.assertIn(hashlib.sha256(notice.read_bytes()).hexdigest(), (notice.parent / "PROVENANCE.md").read_text())
        self.assertIn("ICU License - ICU 1.8.1 to ICU 57.1", notice.read_text())
        self.assertIn("Chinese/Japanese Word Break Dictionary Data", notice.read_text())
        self.assertIn("File: config.guess", notice.read_text())
        self.assertIn("icu/LICENSE", runtime.notice_files({"platform": "Linux"}))
        for system in ("Darwin", "Windows"):
            other_components = runtime.components({"platform": system})
            self.assertNotIn(item, other_components)
            self.assertFalse(any(name.startswith("ICU-") for name in runtime.source_entries(other_components)))
            self.assertNotIn("icu/LICENSE", runtime.notice_files({"platform": system}))

    def test_linux_icu_origin_version_name_and_bytes_fail_closed(self):
        import copy
        with ContainedTemporaryDirectory() as directory:
            qt = Path(directory) / "qt"
            (qt / "lib").mkdir(parents=True)
            item = copy.deepcopy(next(v for v in runtime.components({"platform": "Linux"}) if v["name"] == "ICU"))
            name = "libicuuc.so.73"
            producer = qt / "lib" / item["qtRuntime"]["files"][name]["file"]
            producer.write_bytes(b"synthetic trusted ICU producer")
            item["qtRuntime"]["files"][name]["sha256"] = runtime.digest(producer)
            observed = qt / "lib" / name
            observed.symlink_to(producer.name)
            info = {"platform": "Linux", "qt_root": str(qt), "qt_version": item["qtRuntime"]["qtVersion"]}
            with patch.object(runtime, "components", return_value=[item]):
                self.assertEqual(runtime.linux_qt_companion(info, name, observed)[0], producer.resolve())
                outside = Path(directory) / name
                outside.write_bytes(producer.read_bytes())
                with self.assertRaisesRegex(ValueError, "origin"):
                    runtime.linux_qt_companion(info, name, outside)
                for bad in ("libicuio.so.73", "libicuuc.so.74", "libicuuc.so.73.bak"):
                    with self.subTest(name=bad), self.assertRaisesRegex(ValueError, "undeclared"):
                        runtime.linux_qt_companion(info, bad, observed)
                with self.assertRaisesRegex(ValueError, "undeclared"):
                    runtime.linux_qt_companion({**info, "qt_version": "6.12.0"}, name, observed)
                with self.assertRaisesRegex(ValueError, "require Linux"):
                    runtime.linux_qt_companion({**info, "platform": "Windows"}, name, observed)
                producer.write_bytes(producer.read_bytes() + b"corrupt")
                with self.assertRaisesRegex(ValueError, "producer digest"):
                    runtime.linux_qt_companion(info, name, observed)
                producer.unlink()
                producer.symlink_to(outside)
                with self.assertRaisesRegex(ValueError, "origin"):
                    runtime.linux_qt_companion(info, name, observed)

    def test_linux_icu_exact_relocation_and_complete_inventory_are_required(self):
        import copy
        with ContainedTemporaryDirectory() as directory:
            qt, stage = Path(directory) / "qt", Path(directory) / "stage"
            (qt / "lib").mkdir(parents=True)
            stage.mkdir()
            item = copy.deepcopy(next(v for v in runtime.components({"platform": "Linux"}) if v["name"] == "ICU"))
            for name, entry in item["qtRuntime"]["files"].items():
                producer = qt / "lib" / entry["file"]
                producer.write_bytes(b"synthetic ICU " + name.encode())
                entry["sha256"] = runtime.digest(producer)
                (qt / "lib" / name).symlink_to(producer.name)
                (stage / name).write_bytes(producer.read_bytes() + b" relocated ORIGIN")
            info = {"platform": "Linux", "qt_root": str(qt), "qt_version": item["qtRuntime"]["qtVersion"]}
            def relocate(*args):
                self.assertEqual(args[:3], ("patchelf", "--set-rpath", "$ORIGIN"))
                path = args[-1]
                path.write_bytes(path.read_bytes() + b" relocated ORIGIN")
                return ""
            producers = {name: qt / "lib" / entry["file"] for name, entry in item["qtRuntime"]["files"].items()}
            receipt = {"outputs": {name: runtime.digest(path) for name, path in producers.items()}, "binding": {"recipeSHA256": "synthetic-recipe"}}
            with patch.object(runtime, "components", return_value=[item]), patch.object(runtime, "run", side_effect=relocate), \
                    patch.object(runtime, "linux_icu_producers", return_value=(producers, receipt)):
                proof = runtime.verify_linux_qt_companions(Path(directory), info, stage)
                self.assertEqual(len(proof), 3)
                self.assertTrue(all(v["producerSHA256"] != v["deployedSHA256"] for v in proof))
                name = next(iter(item["qtRuntime"]["files"]))
                path = stage / name
                original = path.read_bytes()
                path.write_bytes(original + b"tamper")
                with self.assertRaisesRegex(ValueError, "relocated digest"):
                    runtime.verify_linux_qt_companions(Path(directory), info, stage)
                path.unlink()
                with self.assertRaisesRegex(ValueError, "inventory"):
                    runtime.verify_linux_qt_companions(Path(directory), info, stage)
                path.symlink_to(qt / "lib" / name)
                with self.assertRaisesRegex(ValueError, "inventory"):
                    runtime.verify_linux_qt_companions(Path(directory), info, stage)
                path.unlink()
                path.write_bytes(original)
                (stage / "libicuio.so.73").write_bytes(b"unselected tool library")
                with self.assertRaisesRegex(ValueError, "inventory"):
                    runtime.verify_linux_qt_companions(Path(directory), info, stage)
            self.assertEqual(runtime.verify_linux_qt_companions(Path(directory), {"platform": "Windows"}, stage), [])

    def test_icu_source_build_cache_refuses_input_source_and_output_drift(self):
        import copy, shutil
        builder = runtime.linux_icu_builder()
        with (ContainedTemporaryDirectory() as directory,
              patch.object(builder.shutil, "which") as find_tool,
              patch.object(builder.subprocess, "check_output", return_value="fixture tool 1.0\n")):
            root = Path(directory)
            source = root / "icu"
            source.mkdir()
            (source / "fixture.c").write_text("int sample;\n")
            (source / "data").mkdir()
            (source / "data/sub.txt").write_text("nested")
            (source / "data.txt").write_text("sibling")
            prefix = root / "prefix/lib"
            prefix.mkdir(parents=True)
            for name in builder.FILES.values():
                (prefix / name).write_bytes(b"synthetic compiled " + name.encode())
            archive = root / "source.tar.gz"
            with tarfile.open(archive, "w:gz") as packed:
                packed.add(source, arcname="icu")
            component = {"version": "73.2", "sha256": runtime.digest(archive)}
            # This verifies stored tool identities; it never compiles ICU.
            # Bind real fixture bytes without requiring POSIX tools on Windows.
            compilers = {"CC": root / "fixture-cc", "CXX": root / "fixture-cxx"}
            make = root / "fixture-make"
            for name, tool in {**compilers, "make": make}.items():
                tool.write_bytes((name + " fixture tool").encode())
            find_tool.return_value = str(make)
            receipt = {"schema": "bpr.linux-icu-source-build.v1", "binding": builder.binding(component, compilers),
                       "sourceTreeSHA256": builder.tree_digest(source),
                       "outputs": {name: builder.digest(prefix / filename) for name, filename in builder.FILES.items()}}
            record = root / "receipt.json"
            def restore(): record.write_text(json.dumps(receipt))
            restore()
            self.assertEqual(builder.verify(root, component, compilers), receipt)
            for key in ("sourceSHA256", "recipeSHA256", "CFLAGS", "LDFLAGS"):
                changed = copy.deepcopy(receipt)
                changed["binding"][key] = "changed"
                record.write_text(json.dumps(changed))
                with self.subTest(key=key), self.assertRaisesRegex(ValueError, "binding mismatch"):
                    builder.verify(root, component, compilers)
            changed = copy.deepcopy(receipt)
            changed["binding"]["compilers"]["CC"]["sha256"] = "0" * 64
            record.write_text(json.dumps(changed))
            with self.assertRaisesRegex(ValueError, "binding mismatch"):
                builder.verify(root, component, compilers)
            restore()
            original_compiler = compilers["CC"].read_bytes()
            compilers["CC"].write_bytes(original_compiler + b"changed")
            with self.assertRaisesRegex(ValueError, "binding mismatch"):
                builder.verify(root, component, compilers)
            compilers["CC"].write_bytes(original_compiler)
            (source / "fixture.c").write_text("int changed;\n")
            with self.assertRaisesRegex(ValueError, "source drift"):
                builder.verify(root, component, compilers)
            (source / "fixture.c").write_text("int sample;\n")
            output = prefix / next(iter(builder.FILES.values()))
            original_output = output.read_bytes()
            output.write_bytes(original_output + b"tamper")
            with self.assertRaisesRegex(ValueError, "producer digest"):
                builder.verify(root, component, compilers)
            output.write_bytes(original_output)
            with ContainedTemporaryDirectory() as other_directory:
                outside = Path(other_directory)
                for file in prefix.iterdir():
                    shutil.copy2(file, outside / file.name)
                saved_prefix = prefix.with_name("saved-lib")
                prefix.rename(saved_prefix)
                prefix.symlink_to(outside, target_is_directory=True)
                with self.assertRaisesRegex(ValueError, "producer digest"):
                    builder.verify(root, component, compilers)
                prefix.unlink()
                saved_prefix.rename(prefix)
            archive = root / "bad-source.tgz"
            archive.write_bytes(b"not pinned source")
            fresh = root / "never-created"
            with self.assertRaisesRegex(ValueError, "archive digest mismatch"):
                builder.prepare(fresh, archive, component, compilers)
            self.assertFalse(fresh.exists())

    def test_native_baseline_does_not_silently_rise(self):
        for identity in (('ubuntu', '24.04'), ('ubuntu', '26.10'), ('debian', '13')):
            with self.subTest(identity=identity), patch.object(Path, "read_text", return_value=f'ID={identity[0]}\nVERSION_ID="{identity[1]}"\n'):
                with self.assertRaisesRegex(ValueError, "not a supported"):
                    runtime.linux_baseline()
        with patch.object(Path, "read_text", return_value='ID=ubuntu\nVERSION_ID="26.04"\n'), patch.object(runtime.platform, "machine", return_value="x86_64"):
            self.assertEqual(runtime.linux_baseline(), {"distribution": ("ubuntu", "26.04"), "glibcFloor": "2.43", "cpuFloor": "x86-64"})
            self.assertEqual(runtime.linux_target(), "linux-ubuntu-26.04-x64")
            with patch.object(runtime.platform, "machine", return_value="aarch64"), self.assertRaisesRegex(ValueError, "require x86_64"):
                runtime.linux_baseline()
        with patch.object(Path, "read_text", return_value='ID=rhel\nVERSION_ID="10.0"\n'), patch.object(runtime.platform, "machine", return_value="x86_64"):
            self.assertEqual(runtime.linux_baseline()["cpuFloor"], "x86-64-v3")
            self.assertEqual(runtime.linux_baseline()["glibcFloor"], "2.39")

    def test_source_name_refuses_obsolete_ubuntu_target(self):
        info = {"platform": "Linux", "version": "1.2.3", "target": "linux-ubuntu-26.04-x64"}
        self.assertEqual(runtime.source_asset_name(info), "Source-BetterPullReview-1.2.3-linux-ubuntu-26.04-x64-corresponding-source.zip")
        info["target"] = "linux-ubuntu-24.04-x64"
        with self.assertRaisesRegex(ValueError, "invalid Linux release target"):
            runtime.source_asset_name(info)

    @unittest.skipUnless(sys.platform == "linux", "the Linux CPack definition requires its native producer; run on Linux")
    def test_linux_cpack_default_matches_native_baseline(self):
        # Configure the production install definition in a tiny native graph;
        # no product dependency acquisition, compilation or installation runs.
        with ContainedTemporaryDirectory() as directory:
            source, build = Path(directory) / "source", Path(directory) / "build"
            source.mkdir()
            (source / "fixture.cpp").write_text("int main() { return 0; }\n")
            (source / "CMakeLists.txt").write_text(f'''cmake_minimum_required(VERSION 3.26)
project(package_baseline_fixture VERSION 1.2.3 LANGUAGES CXX)
set(CMAKE_BUILD_TYPE Release)
set(BUILD_TESTING OFF)
set(BPR_RELEASE_JSON "null")
set(BPR_BUILD_AGENT_INTEGRATIONS OFF)
set(BPR_BUILD_LOCAL_AUTOMATION OFF)
set(CMAKE_INSTALL_PREFIX /usr)
set(Qt6_DIR "{ROOT.as_posix()}/fixture-qt/lib/cmake/Qt6")
set(BPR_PRODUCT_QT_VERSION 6.12.0)
add_executable(app_better_pull_review fixture.cpp)
add_executable(tool_better_pull_review_agent_supervisor fixture.cpp)
add_executable(tool_better_pull_review_gh_avatar_helper fixture.cpp)
add_library(better_pull_review_xdiff SHARED fixture.cpp)
set_target_properties(better_pull_review_xdiff PROPERTIES OUTPUT_NAME bpr_xdiff)
add_library(mimalloc SHARED fixture.cpp)
set_target_properties(mimalloc PROPERTIES VERSION 3 SOVERSION 3)
set(BPR_MIMALLOC_ACTIVE ON)
set(PROJECT_SOURCE_DIR "{ROOT.as_posix()}")
include("{ROOT.as_posix()}/packaging/Install.cmake")
''')
            runtime.run("cmake", "-S", source, "-B", build)
            info = json.loads((build / "_bpr/package-inputs.json").read_text())
            self.assertIsNone(info["releaseCohort"])
            self.assertEqual(info["target"], runtime.linux_target())
            self.assertEqual(info["private_libraries"], {"libbpr_xdiff.so": str(build / "libbpr_xdiff.so"),
                                                         "libmimalloc.so.3": str(build / "libmimalloc.so.3")})
            expected = "DEB" if runtime.linux_baseline()["distribution"][0] == "ubuntu" else "RPM"
            self.assertIn(f'set(CPACK_GENERATOR "{expected}")', (build / "CPackConfig.cmake").read_text())

    def test_development_build_cannot_package(self):
        with ContainedTemporaryDirectory() as directory:
            build = Path(directory)
            (build / "_bpr").mkdir()
            (build / "_bpr/package-inputs.json").write_text("{}")
            (build / "CMakeCache.txt").write_text("BUILD_TESTING:BOOL=ON\n")
            with self.assertRaisesRegex(ValueError, "BUILD_TESTING"):
                runtime.inputs(build)

    def test_package_qt_version_matches_provider_and_corresponding_source(self):
        version = next(item["version"] for item in runtime.components({"platform": runtime.platform.system()}) if item["name"] == "QtBase")
        self.assertIn(f'set(BPR_QT_VERSION "{version}")', (ROOT / "cmake/BprQtProvider.cmake").read_text())
        with ContainedTemporaryDirectory() as directory:
            build = Path(directory)
            (build / "_bpr").mkdir()
            (build / "CMakeCache.txt").write_text("BUILD_TESTING:BOOL=OFF\nBPR_DISTRIBUTION_BUILD:BOOL=ON\nCMAKE_BUILD_TYPE:STRING=Release\n")
            info = {"schema": "bpr.package-inputs.v1", "source": str(ROOT), "platform": runtime.platform.system(), "qt_version": version,
                    "private_libraries": {name: str(build / Path(name).name) for name in runtime.PRIVATE_LIBRARIES[runtime.platform.system()]}}
            path = build / "_bpr/package-inputs.json"
            path.write_text(json.dumps(info))
            self.assertEqual(runtime.inputs(build)["qt_version"], version)
            info["qt_version"] = "6.10.3"
            path.write_text(json.dumps(info))
            with self.assertRaisesRegex(ValueError, "pinned Qt version"):
                runtime.inputs(build)

    def test_private_producer_declarations_cannot_grant_unknown_library_authority(self):
        with ContainedTemporaryDirectory() as directory:
            root = Path(directory)
            library = root / "bpr_xdiff.dll"
            info = {"platform": "Windows", "private_libraries": {name: str(root / name) for name in runtime.PRIVATE_LIBRARIES["Windows"]}}
            self.assertEqual(runtime.private_library_producers(info), [root / name for name in runtime.PRIVATE_LIBRARIES["Windows"]])
            for declaration in ({}, {"unknown.dll": str(root / "unknown.dll")},
                                {**info["private_libraries"], "unknown.dll": str(root / "unknown.dll")}):
                with self.subTest(declaration=declaration), self.assertRaisesRegex(ValueError, "declaration mismatch"):
                    runtime.private_library_producers({"platform": "Windows", "private_libraries": declaration})
            for path in ("bpr_xdiff.dll", str(root / "other.dll"), None):
                with self.subTest(path=path), self.assertRaisesRegex(ValueError, "invalid private-library producer path"):
                    runtime.private_library_producers({"platform": "Windows", "private_libraries": {**info["private_libraries"], library.name: path}})

    def test_private_producer_must_belong_to_the_selected_native_build(self):
        with ContainedTemporaryDirectory() as directory:
            root = Path(directory)
            build = root / "selected-build"
            (build / "_bpr").mkdir(parents=True)
            (build / "CMakeCache.txt").write_text("BUILD_TESTING:BOOL=OFF\nBPR_DISTRIBUTION_BUILD:BOOL=ON\nCMAKE_BUILD_TYPE:STRING=Release\n")
            version = next(item["version"] for item in runtime.components({"platform": "Windows"}) if item["name"] == "QtBase")
            info = {"schema": "bpr.package-inputs.v1", "source": str(ROOT), "platform": "Windows", "qt_version": version,
                    "private_libraries": {name: str(root / "unselected-build" / name) for name in runtime.PRIVATE_LIBRARIES["Windows"]}}
            path = build / "_bpr/package-inputs.json"
            path.write_text(json.dumps(info))
            with patch.object(runtime.platform, "system", return_value="Windows"):
                with self.assertRaisesRegex(ValueError, "outside the selected build"):
                    runtime.inputs(build)
                info["private_libraries"] = {name: str(build / name) for name in runtime.PRIVATE_LIBRARIES["Windows"]}
                path.write_text(json.dumps(info))
                self.assertEqual(runtime.inputs(build)["private_libraries"], info["private_libraries"])

    def test_unpinned_cached_source_is_refused_without_network(self):
        with ContainedTemporaryDirectory() as directory:
            build = Path(directory)
            (build / "release-sources").mkdir()
            (build / "release-sources/Example-1.tar.gz").write_bytes(b"tampered")
            item = {"name": "Example", "version": "1", "url": "https://example.invalid/a.tar.gz", "sha256": "0" * 64}
            with patch.object(runtime, "components", return_value=[item]), patch.object(runtime.urllib.request, "urlopen") as network:
                with self.assertRaisesRegex(ValueError, "digest mismatch"):
                    runtime.source_archives(build, {})
                network.assert_not_called()

    def test_qt_runtime_graph_excludes_unshipped_build_tools(self):
        with ContainedTemporaryDirectory() as directory:
            root = Path(directory)
            (root / "sbom").mkdir()
            packages = [{"SPDXID": "p-" + name, "name": name} for name in ("Core", "Gui", "Widgets", "Network", "rcc", "pcre2")]
            files = [{"SPDXID": "f-" + name, "fileTypes": ["BINARY"], "fileName": "bin/Qt6" + name + ".dll"} for name in ("Core", "Gui", "Widgets", "Network", "rcc")]
            relations = [{"spdxElementId": "p-" + name, "relatedSpdxElement": "f-" + name, "relationshipType": "CONTAINS"} for name in ("Core", "Gui", "Widgets", "Network", "rcc")]
            relations.append({"spdxElementId": "p-Core", "relatedSpdxElement": "p-pcre2", "relationshipType": "DEPENDS_ON"})
            (root / "sbom/qtbase-6.12.0.spdx.json").write_text(json.dumps({"documentNamespace": "example", "packages": packages, "files": files, "relationships": relations}))
            stage = root / "stage"
            stage.mkdir()
            for name in ("Core", "Gui", "Widgets", "Network"):
                (stage / ("Qt6" + name + ".dll")).touch()
            selected = runtime.qt_records({"qt_root": str(root), "qt_version": "6.12.0"}, stage)
            self.assertEqual({item["name"] for item in selected["packages"]}, {"Core", "Gui", "Widgets", "Network", "pcre2"})

    def test_deployed_svg_and_webp_join_exact_module_closures_on_each_platform(self):
        courses = [
            ("Windows", "Qt6Svg.dll", "qwebp.dll", "Qt6{}.dll", False),
            ("Windows", "Qt6Svg.dll", "qwebp.dll", "Qt6{}.dll", True),
            ("Darwin", "QtSvg", "libqwebp.dylib", "Qt{}", False),
            ("Linux", "libQt6Svg.so.6", "libqwebp.so", "libQt6{}.so.6", False),
            ("Linux", "libQt6Svg.so.6.12.0", "libqwebp.so", "libQt6{}.so.6.12.0", False),
        ]
        for system, svg, webp, template, uppercase in courses:
            with self.subTest(system=system, svg=svg, uppercase=uppercase), ContainedTemporaryDirectory() as directory:
                root = Path(directory)
                (root / "sbom").mkdir()
                stage = root / "stage"
                stage.mkdir()
                def document(module, names, files):
                    record = {"documentNamespace": module, "packages": [], "files": [], "relationships": [],
                              "hasExtractedLicensingInfos": [{"licenseId": module, "extractedText": module + " licence"}]}
                    for name, filename in zip(names, files):
                        record["packages"].append({"SPDXID": "p-" + name, "name": name})
                        record["files"].append({"SPDXID": "f-" + name, "fileName": "bin/" + filename, "fileTypes": ["BINARY"]})
                        record["relationships"].append({"spdxElementId": "p-" + name, "relatedSpdxElement": "f-" + name, "relationshipType": "CONTAINS"})
                    return record
                base_names = ["Core", "Gui", "Widgets", "Network"]
                documents = {
                    "qtbase": document("qtbase", base_names, [template.format(name) for name in base_names]),
                    "qtsvg": document("qtsvg", ["Svg", "unshipped-svg-tool"], [svg, "svg-tool"]),
                    "qtimageformats": document("qtimageformats", ["WebPPlugin"], [webp]),
                }
                documents["qtimageformats"]["packages"].append({"SPDXID": "p-webp", "name": "BundledWebP"})
                documents["qtimageformats"]["relationships"].append({"spdxElementId": "p-WebPPlugin", "relatedSpdxElement": "p-webp", "relationshipType": "STATIC_LINK"})
                for name, record in documents.items():
                    (root / f"sbom/{name}-6.12.0.spdx.json").write_text(json.dumps(record))
                for name in [*(template.format(name) for name in base_names), svg, webp]:
                    (stage / (name.upper() if uppercase else name)).touch()
                module_info = {"qt_root": str(root), "qt_version": "6.12.0", "platform": system}
                selected = runtime.qt_records(module_info, stage)
                self.assertEqual({item["name"] for item in selected["packages"]}, {*base_names, "Svg", "WebPPlugin", "BundledWebP"})
                expected_names = {p.name.lower() if system == "Windows" else p.name for p in stage.iterdir()}
                self.assertEqual({Path(item["fileName"]).name.lower() if system == "Windows" else Path(item["fileName"]).name for item in selected["files"]}, expected_names)
                self.assertEqual({item["licenseId"] for item in selected["hasExtractedLicensingInfos"]}, set(documents))
                # Exercise generated notices/provenance/SPDX together. Only the
                # synthetic upstream archive transport is stubbed here; separate
                # source-asset tests verify complete archive bytes and digests.
                import verify_release_security as security
                info = {**module_info, "version": "1.0.0"}
                legal = runtime.legal_root(stage, info)
                notice = root / "msvc-notice.txt"
                notice.write_text("synthetic licensed runtime notice")
                if system == "Windows":
                    (stage / "MSVCP140.dll").touch()
                provenance = runtime.source_provenance(info, "a" * 40, "b" * 64)
                empty = root / "empty.tar"
                (root / "_bpr").mkdir()
                (root / "_bpr/LibArchive-NOTICES.txt").write_text("synthetic LibArchive notice")
                with tarfile.open(empty, "w"):
                    pass
                with patch.object(runtime, "source_archives", return_value={name: empty for name in ("QtBase", "QtSvg", "QtImageFormats", "KSyntaxHighlighting")}), \
                        patch.object(runtime, "prepare_source_asset", return_value=provenance), \
                        patch.dict("os.environ", {"BPR_MSVC_REDISTRIBUTION_NOTICE": str(notice)}):
                    runtime.notices(root, info, stage)
                output = root / "final.spdx.json"
                with patch.object(runtime, "verify_source_asset"), \
                        patch.object(runtime, "run", side_effect=["a" * 40, "", "2026-10-19T00:00:00+00:00"]):
                    runtime.audit(root, info, stage, output)
                final = json.loads(output.read_text())
                product = next(item for item in final["packages"] if item["SPDXID"] == "SPDXRef-BetterPullReview")
                self.assertEqual(product["licenseDeclared"], "MIT")
                self.assertEqual(product["licenseConcluded"], "NOASSERTION")
                self.assertEqual(product["copyrightText"], "Copyright (c) 2026 BetterPullReview contributors")
                self.assertTrue({"Svg", "WebPPlugin", "BundledWebP"}.issubset({item["name"] for item in final["packages"]}))
                self.assertTrue({"QtSvg", "QtImageFormats"}.issubset({item["name"] for item in provenance["components"]}))
                notices = (legal / "THIRD-PARTY-NOTICES.txt").read_text()
                self.assertIn("qtsvg licence", notices)
                self.assertIn("qtimageformats licence", notices)
                self.assertIn("matching private Qt DLLs/shared objects and plugins", (legal / "SOURCE-OFFERS.txt").read_text())
                self.assertEqual(security.source_and_notices(stage, output, info)["qt_packages"], 7)
                installed = legal / "qt-runtime-provenance.json"
                recorded = json.loads(installed.read_text())
                recorded["packages"] = [item for item in recorded["packages"] if item["name"] != "Svg"]
                installed.write_text(json.dumps(recorded))
                with self.assertRaisesRegex(ValueError, "qt-runtime-provenance-drift"):
                    security.source_and_notices(stage, output, info)
                # Required module evidence cannot silently fall back to qtbase.
                for module in ("qtsvg", "qtimageformats"):
                    path = root / f"sbom/{module}-6.12.0.spdx.json"
                    saved = path.read_bytes()
                    path.unlink()
                    with self.assertRaises(FileNotFoundError):
                        runtime.qt_records(module_info, stage)
                    path.write_bytes(saved)

    def test_unshipped_module_documents_are_not_selected_by_substrings(self):
        with ContainedTemporaryDirectory() as directory:
            root = Path(directory)
            (root / "sbom").mkdir()
            record = {"files": []}
            (root / "sbom/qtbase-6.12.0.spdx.json").write_text(json.dumps(record))
            info = {"qt_root": str(root), "qt_version": "6.12.0"}
            self.assertEqual(runtime.qt_upstream_records(info, {"QtSvg-backup", "qwebp.dll.bak", "unrelated.dll"}), record)
            for name in ("Qt6Svg.dll", "QT6SVG.DLL", "qwebp.dll", "QWEBP.DLL"):
                with self.subTest(name=name), self.assertRaises(FileNotFoundError):
                    runtime.qt_upstream_records(info, {name})

    def test_installed_audit_needs_source(self):
        with ContainedTemporaryDirectory() as directory:
            root = Path(directory)
            with patch.object(runtime, "run", return_value="a" * 40), self.assertRaises(FileNotFoundError):
                runtime.audit(root, {"platform": "Linux"}, root, root / "sbom.json")

    def test_notices_keep_sources_outside_every_platform_runtime(self):
        for system in ("Darwin", "Windows", "Linux"):
            with self.subTest(system=system), ContainedTemporaryDirectory() as directory:
                build = Path(directory)
                stage = build / "runtime"
                stage.mkdir()
                cache = build / "release-sources"
                cache.mkdir()
                declared = []
                for name in ("QtBase", "QtSvg", "QtImageFormats", "KSyntaxHighlighting"):
                    path = cache / f"{name}-1.tar.gz"
                    with tarfile.open(path, "w:gz") as archive:
                        entry = tarfile.TarInfo(name + "/LICENSES/fixture.txt")
                        entry.size = 7
                        archive.addfile(entry, io.BytesIO(b"license"))
                        if name == "QtImageFormats":
                            # RFC-BPR-0084. libwebp's own licence inside qwebp.
                            webp = tarfile.TarInfo(name + "/src/3rdparty/libwebp/COPYING")
                            webp.size = 18
                            archive.addfile(webp, io.BytesIO(b"libwebp-copying-ok"))
                    declared.append({"name": name, "version": "1", "url": "https://example.invalid/source.tar.gz", "sha256": runtime.digest(path)})
                (build / "_bpr").mkdir()
                (build / "_bpr/LibArchive-NOTICES.txt").write_text("LibArchive notice")
                msvc = build / "msvc.txt"
                msvc.write_text("Toolchain notice fixture")
                info = {"platform": system, "version": "1.2.3"}
                with (patch.object(runtime, "components", return_value=declared),
                      patch.object(runtime, "qt_records", return_value={"packages": [], "files": [], "hasExtractedLicensingInfos": []}),
                      patch.object(runtime, "run", return_value="a" * 40),
                      patch.dict(runtime.os.environ, {"BPR_MSVC_REDISTRIBUTION_NOTICE": str(msvc)}),
                      patch.object(runtime.urllib.request, "urlopen") as network):
                    runtime.notices(build, info, stage)
                    notices = (runtime.legal_root(stage, info) / "THIRD-PARTY-NOTICES.txt").read_text(encoding="utf-8")
                    self.assertIn((ROOT / "LICENSE").read_text(encoding="utf-8"), notices)
                    self.assertIn("libwebp-copying-ok", notices, "libwebp's licence travels with qwebp")
                    provenance = runtime.installed_source_provenance(stage, info, "a" * 40)
                    asset = runtime.source_asset_path(build, info, "a" * 40)
                    runtime.verify_source_asset(asset, provenance)
                    self.assertFalse(list(stage.rglob("*.zip")))
                    offers = (runtime.legal_root(stage, info) / "SOURCE-OFFERS.txt").read_text()
                    for required in ("ABI-compatible", "codesign --force --deep --sign -", "equivalent access", "Retention is indefinite",
                                     "separately replaceable shared library", "libbpr_xdiff.dylib", "bpr_xdiff.dll", "libbpr_xdiff.so",
                                     "git-xdiff-2.56.0.tar.xz", "git-xdiff-2.56.0-build/",
                                     "third_party/git-xdiff/rebuild/README.md",
                                     "No application checkout, CPM or network acquisition is required"):
                        self.assertIn(required, offers)
                    # A new staging location and changed source-cache times must
                    # retain the exact separately distributable archive bytes.
                    for path in cache.iterdir():
                        runtime.os.utime(path, (1_500_000_000, 1_500_000_000))
                    runtime.notices(build, info, stage)
                    self.assertEqual(runtime.digest(asset), provenance["asset"]["sha256"])
                    network.assert_not_called()
                    with self.assertRaisesRegex(ValueError, "outside the installed runtime"):
                        runtime.notices(build, info, stage, stage / asset.name)
                    (stage / "corresponding-source.zip").touch()
                    with self.assertRaisesRegex(ValueError, "not embedded"):
                        runtime.installed_source_provenance(stage, info)

    @unittest.skipIf(runtime.os.name == "nt", "Linux ldd fixture requires POSIX paths; run on a Linux or macOS host")
    def test_linux_deployment_inspects_pinned_provider_before_staged_copies(self):
        with ContainedTemporaryDirectory() as directory:
            build = Path(directory)
            qt, stage = build / "qt", build / "stage"
            stage.mkdir()
            (stage / "better_pull_review").write_bytes(b"\x7fELF")
            # [[BPR-1485]]. The package's own xdiff library, installed beside it.
            xdiff = stage / "libbpr_xdiff.so"
            xdiff.write_bytes(b"\x7fELF")
            (stage / "libmimalloc.so.3").write_bytes(b"\x7fELF")
            for name in runtime.PLUGINS["Linux"]:
                path = qt / "plugins" / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(b"\x7fELF")
            library = qt / "lib/libQt6Core.so.6"
            library.parent.mkdir()
            library.write_bytes(b"\x7fELF")
            import copy
            icu = copy.deepcopy(next(v for v in runtime.components({"platform": "Linux"}) if v["name"] == "ICU"))
            for name, entry in icu["qtRuntime"]["files"].items():
                producer = qt / "lib" / entry["file"]
                producer.write_bytes(b"\x7fELF" + name.encode())
                entry["sha256"] = runtime.digest(producer)
                (qt / "lib" / name).symlink_to(producer.name)

            def inspect(*arguments, env=None):
                if arguments[0] == "ldd":
                    self.assertEqual(env["LD_LIBRARY_PATH"].split(runtime.os.pathsep)[0], str(qt / "lib"))
                    return f" libQt6Core.so.6 => {library} (0x000000)\n libbpr_xdiff.so => {xdiff_source} (0x000000)\n" + "".join(f" {name} => {qt / 'lib' / name} (0x000000)\n" for name in icu["qtRuntime"]["files"])
                if arguments[:2] == ("readelf", "--file-header"):
                    return "Class: ELF64\nMachine: Advanced Micro Devices X86-64\n"
                if arguments[:2] == ("readelf", "--version-info"):
                    return versions
                self.assertEqual(arguments[0], "patchelf")
                return ""

            producers = {name: qt / "lib" / entry["file"] for name, entry in icu["qtRuntime"]["files"].items()}
            receipt = {"outputs": {name: runtime.digest(path) for name, path in producers.items()}, "binding": {"recipeSHA256": "synthetic-recipe"}}
            (stage / "ThirdParty").mkdir()
            versions = "GLIBC_2.43 GLIBCXX_3.4.35"
            xdiff_source = xdiff
            info = {"platform": "Linux", "qt_root": str(qt), "qt_version": icu["qtRuntime"]["qtVersion"]}
            with patch.object(runtime, "prepare_linux_icu", return_value=receipt), patch.object(runtime, "linux_icu_producers", return_value=(producers, receipt)), patch.object(runtime, "components", return_value=[icu]), patch.object(runtime, "linux_baseline", return_value={"glibcFloor": "2.43"}), patch.object(runtime, "run", side_effect=inspect), patch.object(runtime, "notices"), patch.object(runtime, "audit"):
                runtime.deploy(build, info, stage)
            closure = json.loads((stage / "runtime-closure.json").read_text())
            self.assertIn("libQt6Core.so.6", closure["files"])
            self.assertIn("libbpr_xdiff.so", closure["files"])
            with patch.object(runtime, "prepare_linux_icu", return_value=receipt), patch.object(runtime, "linux_icu_producers", return_value=(producers, receipt)), patch.object(runtime, "components", return_value=[icu]), patch.object(runtime, "linux_baseline", return_value={"glibcFloor": "2.43"}), patch.object(runtime, "run", side_effect=inspect), patch.object(runtime, "notices"), patch.object(runtime, "audit"):
                for name in ("qt.conf", "runtime-closure.json", "ThirdParty/icu-runtime-provenance.json"):
                    (stage / name).unlink()
                # An xdiff resolved from outside the package is untrusted...
                xdiff_source = build / "elsewhere/libbpr_xdiff.so"
                with self.assertRaisesRegex(ValueError, "untrusted ELF dependency"):
                    runtime.deploy(build, info, stage)
                xdiff_source = xdiff
                # ...and a package without it is refused before inspection.
                xdiff.unlink()
                with self.assertRaisesRegex(ValueError, "private shared library missing: libbpr_xdiff.so"):
                    runtime.deploy(build, info, stage)
                xdiff.write_bytes(b"\x7fELF")
            self.assertEqual(closure["baseline"], {"glibcFloor": "2.43", "requiredGLIBCXX": ["3.4.35"]})
            for ceiling, versions in (("2.43", "GLIBC_2.44"), ("2.39", "GLIBC_2.43")):
                with self.subTest(ceiling=ceiling), patch.object(runtime, "prepare_linux_icu", return_value=receipt), patch.object(runtime, "linux_icu_producers", return_value=(producers, receipt)), patch.object(runtime, "components", return_value=[icu]), patch.object(runtime, "linux_baseline", return_value={"glibcFloor": ceiling}), patch.object(runtime, "run", side_effect=inspect), patch.object(runtime, "notices"), patch.object(runtime, "audit"):
                    # Prior deployment output is data, not an ELF input.
                    for name in ("qt.conf", "runtime-closure.json", "ThirdParty/icu-runtime-provenance.json"):
                        (stage / name).unlink(missing_ok=True)
                    with self.assertRaisesRegex(ValueError, f"glibc {ceiling} ceiling"):
                        runtime.deploy(build, info, stage)

    def test_linux_sonames_bind_versioned_qt_producer_records(self):
        with ContainedTemporaryDirectory() as directory:
            root = Path(directory)
            (root / "sbom").mkdir()
            names = ("Core", "Gui", "Widgets", "Network")
            packages = [{"SPDXID": "p-" + name, "name": name} for name in names]
            files = [{"SPDXID": "f-" + name, "fileTypes": ["BINARY"], "fileName": "lib/libQt6" + name + ".so.6.12.0"} for name in names]
            relations = [{"spdxElementId": "p-" + name, "relatedSpdxElement": "f-" + name, "relationshipType": "CONTAINS"} for name in names]
            (root / "sbom/qtbase-6.12.0.spdx.json").write_text(json.dumps({"documentNamespace": "example", "packages": packages, "files": files, "relationships": relations}))
            stage = root / "stage"
            stage.mkdir()
            for name in names:
                (stage / ("libQt6" + name + ".so.6")).touch()
            self.assertEqual(len(runtime.qt_records({"qt_root": str(root), "qt_version": "6.12.0"}, stage)["packages"]), 4)

    def test_release_prefix_is_nonpublishing(self):
        script = (ROOT / "tools/release.sh").read_text()
        # The assessment helper has an earlier PREPARE_ONLY branch; bind this
        # public-path assertion to the main local-output branch itself.
        start = script.index('if [[ "${PREPARE_ONLY}" == "1" ]]; then\n    ASSET_BASE=')
        end = script.index('log "Signing nested code', start)
        prefix = script[start:end]
        self.assertIn("exit 0", prefix)
        self.assertNotIn("notarytool", prefix)
        self.assertNotIn("security ", prefix)
        self.assertNotIn('sign "${CODESIGN_IDENTITY}"', prefix)
        self.assertIn("--force --deep --sign - --timestamp=none", prefix)

    def test_final_sbom_does_not_reuse_upstream_file_verification_codes(self):
        with ContainedTemporaryDirectory() as directory:
            root = Path(directory)
            (root / "ThirdParty").mkdir()
            upstream = {"upstreamNamespace": "https://example.invalid/qt-input", "files": [], "relationships": [], "hasExtractedLicensingInfos": [],
                        "packages": [{"SPDXID": "SPDXRef-QtCore", "name": "Core", "filesAnalyzed": True,
                                      "packageVerificationCode": {"packageVerificationCodeValue": "upstream-only"}, "licenseInfoFromFiles": ["MIT"]}]}
            with (patch.object(runtime, "qt_records", return_value=upstream), patch.object(runtime, "components", return_value=[]),
                  patch.object(runtime, "installed_source_provenance"), patch.object(runtime, "verify_source_asset"),
                  patch.object(runtime, "run", side_effect=["a" * 40, "", "2026-09-21T00:00:00+00:00"])):
                runtime.audit(root, {"platform": "Linux", "version": "1.0.0"}, root, root / "sbom.json")
            record = json.loads((root / "sbom.json").read_text())["packages"][1]
            self.assertFalse(record["filesAnalyzed"])
            self.assertNotIn("packageVerificationCode", record)
            self.assertNotIn("licenseInfoFromFiles", record)
            self.assertIn("Qt producer input", record["sourceInfo"])
            self.assertTrue(upstream["packages"][0]["filesAnalyzed"], "full input evidence remains intact")


if __name__ == "__main__":
    unittest.main(testRunner=SkipReportingTestRunner)
