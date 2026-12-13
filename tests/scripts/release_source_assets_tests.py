#!/usr/bin/env python3
"""Exercise separate source assets and the existing publication command offline."""
from __future__ import annotations

import hashlib
import json
import os
import re
import shlex
from pathlib import Path
import shutil
import subprocess
import sys
import unittest
from unittest.mock import patch
import zipfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
from contained_temporary_support import ContainedTemporaryDirectory
from skip_report import SkipReportingTestRunner

sys.path.insert(0, str(ROOT / "packaging"))
import package_runtime as runtime
import package as native_package
import verify_release_sources as release
import release_build_fixture
import plistlib


class SourceAssetTests(unittest.TestCase):
    def setUp(self):
        temporary = ContainedTemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.info = {"version": "1.2.3", "platform": "Darwin"}
        self.revision = "a" * 40
        self.declared = [{"name": "Example", "version": "1", "url": "https://example.invalid/source.zip",
                          "sha256": hashlib.sha256(b"source").hexdigest()}]
        component_patch = patch.object(runtime, "components", return_value=self.declared)
        component_patch.start()
        self.addCleanup(component_patch.stop)
        self.asset = self.root / runtime.source_asset_name(self.info)
        with zipfile.ZipFile(self.asset, "w") as archive:
            archive.writestr("Example-1.zip", b"source")
        self.provenance = runtime.source_provenance(self.info, self.revision, runtime.digest(self.asset))
        self.material = {"source-provenance.json": json.dumps(self.provenance),
                         "SOURCE-OFFERS.txt": "\n".join(self.provenance["asset"].values()),
                         "THIRD-PARTY-NOTICES.txt": "\n".join(self.provenance["asset"].values())}
        self.app_zip, self.sbom = self.root / "app.zip", self.root / "app.spdx.json"
        self.write_package()

    def write_package(self, embedded=False):
        entries = []
        with zipfile.ZipFile(self.app_zip, "w") as archive:
            for name, text in self.material.items():
                relative = "Contents/Resources/ThirdParty/" + name
                archive.writestr("BetterPullReview.app/" + relative, text)
                entries.append({"fileName": "./" + relative, "checksums": [{"algorithm": "SHA256", "checksumValue": hashlib.sha256(text.encode()).hexdigest()}]})
            if self.info.get("releaseCohort"):
                receipt = self.info["releaseCohort"]["allocation"]
                archive.writestr("BetterPullReview.app/Contents/Info.plist", plistlib.dumps({"CFBundleShortVersionString": "1.2.3", "CFBundleVersion": str(receipt["number"]),
                    "BPRReleaseCohort": self.info["releaseCohort"]["cohortDigest"], "BPRReleaseConfiguration": receipt["configurationDigest"]}))
            if embedded:
                archive.writestr("BetterPullReview.app/Contents/Resources/ThirdParty/corresponding-source.zip", b"unexpected")
        self.sbom.write_text(json.dumps({"packages": [{"SPDXID": "SPDXRef-BetterPullReview", "versionInfo": "1.2.3",
            "sourceInfo": runtime.product_source_info(self.info, self.revision, True)}], "files": entries}))

    def verify(self):
        return release.verify(self.app_zip, self.sbom, self.asset, "1.2.3", self.revision)

    def test_exact_separate_asset_and_recipient_references(self):
        self.assertEqual(self.verify()["asset"], self.provenance["asset"])
        for name in ("SOURCE-OFFERS.txt", "THIRD-PARTY-NOTICES.txt"):
            original = self.material[name]
            self.material[name] = "unversioned source offer"
            self.write_package()
            with self.assertRaisesRegex(ValueError, "reference missing"):
                self.verify()
            self.material[name] = original

    def test_builds_and_checksums_sort_before_corresponding_source(self):
        for system, target, extensions in (("Darwin", "macos-universal", (".dmg", ".zip")),
                                           ("Windows", "windows-x64", (".msi",)),
                                           ("Linux", "linux-x64", (".deb", ".rpm"))):
            with self.subTest(platform=system):
                base = f"BetterPullReview-1.2.3-{target}"
                source = runtime.source_asset_name({**self.info, "platform": system})
                builds = [base + suffix for extension in extensions for suffix in (extension, extension + ".sha256")]
                sources = [source, source + ".sha256"]
                self.assertEqual(sorted(builds + sources), sorted(builds) + sources)
                self.assertTrue(runtime.source_asset_url({**self.info, "platform": system}).endswith("/" + source))

    def test_missing_corrupt_renamed_or_embedded_source_is_refused(self):
        saved = self.asset.read_bytes()
        self.asset.unlink()
        with self.assertRaisesRegex(ValueError, "missing or misnamed"):
            self.verify()
        self.asset.write_bytes(b"substituted source")
        with self.assertRaisesRegex(ValueError, "digest mismatch"):
            self.verify()
        self.asset.write_bytes(saved)
        renamed = self.asset.with_name("corresponding-source.zip")
        self.asset.rename(renamed)
        with self.assertRaisesRegex(ValueError, "missing or misnamed"):
            release.verify(self.app_zip, self.sbom, renamed, "1.2.3", self.revision)
        renamed.rename(self.asset)
        self.write_package(embedded=True)
        with self.assertRaisesRegex(ValueError, "embedded"):
            self.verify()

    def test_rehashed_stale_version_revision_or_source_url_is_refused(self):
        for section, key, value in (("release", "version", "1.2.2"), ("release", "sourceRevision", "b" * 40),
                                    ("asset", "url", "https://example.invalid/latest.zip"), ("asset", "name", "corresponding-source.zip")):
            with self.subTest(key=key):
                changed = json.loads(json.dumps(self.provenance))
                changed[section][key] = value
                self.material["source-provenance.json"] = json.dumps(changed)
                self.write_package()
                with self.assertRaisesRegex(ValueError, "corresponding source"):
                    self.verify()

    def test_source_offer_must_match_actual_zip_and_spdx(self):
        original = self.sbom.read_bytes()
        self.material["SOURCE-OFFERS.txt"] += "changed"
        self.write_package()
        self.sbom.write_bytes(original)
        with self.assertRaisesRegex(ValueError, "differs from SPDX"):
            self.verify()

    def test_native_package_driver_emits_source_beside_each_installer(self):
        for system, generator, extension in (("Windows", "WIX", ".msi"), ("Linux", "DEB", ".deb"), ("Linux", "RPM", ".rpm")):
            with self.subTest(generator=generator):
                build = self.root / ("build-" + generator)
                build.mkdir()
                output = self.root / ("output-" + generator)
                info = {**self.info, "platform": system}
                if system == "Linux":
                    info["target"] = "linux-ubuntu-26.04-x64" if generator == "DEB" else "linux-rhel-10-x64"
                source = runtime.source_asset_path(build, info, self.revision)
                source.parent.mkdir(parents=True)
                source.write_bytes(self.asset.read_bytes())
                provenance = runtime.source_provenance(info, self.revision, runtime.digest(source))
                def cpack(command, **kwargs):
                    if command[0] != "cpack":
                        return
                    (output / ("fixture" + extension)).write_bytes(b"installer")
                    installed = output / "_CPack_Packages/runtime"
                    legal = installed / "ThirdParty"
                    legal.mkdir(parents=True)
                    (installed / "sbom.spdx.json").write_text("{}")
                    (legal / "source-provenance.json").write_text(json.dumps(provenance))
                    for name in ("SOURCE-OFFERS.txt", "THIRD-PARTY-NOTICES.txt"):
                        (legal / name).write_text("\n".join(provenance["asset"].values()))
                with (patch.object(sys, "argv", ["package.py", "--build", str(build), "--output", str(output), "--generator", generator]),
                      patch.object(runtime, "inputs", return_value=info),
                      patch.object(runtime, "run", side_effect=lambda *args: "" if args[-1] == "--porcelain" else self.revision),
                      patch.object(runtime, "linux_baseline", return_value={"distribution": ["ubuntu" if generator == "DEB" else "rhel", "fixture"]}),
                      patch.object(native_package.subprocess, "run", side_effect=cpack)):
                    native_package.main()
                self.assertEqual((output / source.name).read_bytes(), source.read_bytes())
                self.assertIn(f"{runtime.digest(source)}  {source.name}", (output / ("fixture" + extension + ".sha256")).read_text())
                self.assertEqual(json.loads((output / ("fixture" + extension + ".provenance.json")).read_text())["products"][source.name], runtime.digest(source))
                self.assertFalse(list((output / "_CPack_Packages").rglob("*.zip")))

    def publisher_fixture(self):
        # Only fixture git/gh executables can run here. This exercises the real
        # shell command, its checksum gates and Python verifier without a remote.
        release_cohort = release_build_fixture.cohort("1.2.3", self.revision)
        self.info["releaseCohort"] = release_cohort
        previous = self.asset
        self.asset = self.root / runtime.source_asset_name(self.info)
        shutil.copyfile(previous, self.asset)
        self.provenance = runtime.source_provenance(self.info, self.revision, runtime.digest(self.asset))
        self.material = {"source-provenance.json": json.dumps(self.provenance),
                         "SOURCE-OFFERS.txt": "\n".join(self.provenance["asset"].values()),
                         "THIRD-PARTY-NOTICES.txt": "\n".join(self.provenance["asset"].values())}
        self.write_package()
        repo = self.root / "fixture-repo"
        for path in ("tools/publish-release.sh", "packaging/package_runtime.py", "packaging/verify_release_sources.py"):
            destination = repo / path
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(ROOT / path, destination)
        release_build_fixture.checker_bridge(repo)
        cohort_path = self.root / "cohort.json"
        runtime.write_json(cohort_path, release_cohort)
        (repo / "packaging/dependencies.json").write_text(json.dumps({"components": self.declared}))
        (repo / "CMakeLists.txt").write_text("project(\n VERSION 1.2.3\n)\n")
        notes = repo / "notes.md"
        notes.write_text("| System | Download |\n|---|---|\n| macOS 14.4+ · Universal | [Download DMG](fixture) |\n\n## Changes since [1.2.2](fixture)\n\n### Fixed\n\n- Fixture release only.\n")
        dist = repo / "build/releases/1.2.3-build.1"
        dist.mkdir(parents=True)
        base = "BetterPullReview-1.2.3-build.1-macos-universal"
        files = {base + ".dmg": b"fixture DMG", base + ".zip": self.app_zip.read_bytes(),
                 base + ".spdx.json": self.sbom.read_bytes(), self.asset.name: self.asset.read_bytes()}
        for name, payload in files.items():
            (dist / name).write_bytes(payload)
            (dist / (name + ".sha256")).write_text(f"{hashlib.sha256(payload).hexdigest()}  {name}\n")
        alias = "BetterPullReview-1.2.3-macos-universal.zip"
        files[alias] = self.app_zip.read_bytes()
        (dist / alias).write_bytes(files[alias])
        (dist / (alias + ".sha256")).write_text(f"{hashlib.sha256(files[alias]).hexdigest()}  {alias}\n")
        commands = self.root / "commands.jsonl"
        fake_bin = self.root / "bin"
        fake_bin.mkdir()
        stub = f'''#!{sys.executable}
import json, os, pathlib, sys
tool = pathlib.Path(sys.argv[0]).name
args = sys.argv[1:]
with pathlib.Path({str(commands)!r}).open("a") as stream:
    stream.write(json.dumps([tool, *args]) + "\\n")
if tool == "git":
    args = args[2:] if args[:1] == ["-C"] else args
    if args[:2] == ["rev-parse", "--verify"]: sys.exit(1)
    if args[:1] == ["branch"]: print(os.environ.get("FIXTURE_BRANCH", "main"))
    if args == ["rev-parse", "HEAD"]: print({self.revision!r})
    if args == ["remote", "get-url", "--push", "--all", "origin"]:
        print(os.environ.get("FIXTURE_PUSH_URL", "https://github.com/MikeMarcin/BetterPullReview.git"))
else:
    if args[:2] == ["repo", "view"]:
        if os.environ.get("FIXTURE_REPO_QUERY_FAIL"): sys.exit(1)
        calls = [json.loads(line) for line in pathlib.Path({str(commands)!r}).read_text().splitlines()]
        count = sum(call[:3] == ["gh", "repo", "view"] for call in calls)
        states = os.environ.get("FIXTURE_VISIBILITY", "PRIVATE").split(",")
        print(os.environ.get("FIXTURE_REPOSITORY", "MikeMarcin/BetterPullReview") + "\\t" + states[min(count - 1, len(states) - 1)])
    created = pathlib.Path({str(self.root / "created")!r})
    if args[:2] == ["api", "--paginate"] and created.exists(): print(created.read_text())
    if args[:2] == ["release", "create"]: created.write_text(args[2])
'''
        for name in ("git", "gh"):
            path = fake_bin / name
            path.write_text(stub)
            path.chmod(0o755)
        environment = {**runtime.os.environ, "PATH": str(fake_bin) + runtime.os.pathsep + runtime.os.environ["PATH"]}
        command = ["bash", str(repo / "tools/publish-release.sh"), "--version", "1.2.3", "--notes-file", str(notes), "--prerelease", "--cohort", str(cohort_path)]
        return command, environment, commands, dist, files

    @staticmethod
    def publication_mutations(commands):
        result = []
        for call in map(json.loads, commands.read_text().splitlines()):
            if call[0] == "git" and len(call) > 3 and call[3] in ("tag", "push"):
                result.append(call[3])
            elif call[:3] == ["gh", "release", "create"]:
                result.append("release-create")
        return result

    @unittest.skipIf(sys.platform == "win32", "the publisher requires Bash")
    def test_publication_checks_and_upload_set_use_same_source_asset(self):
        command, environment, commands, dist, files = self.publisher_fixture()
        source = dist / self.asset.name
        payload = source.read_bytes()
        source.unlink()
        for flags in ([], ["--public"]):
            result = subprocess.run(command + flags + ["--dry-run"], env=environment, text=True, capture_output=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("Release artifact is absent", result.stderr)
            self.assertFalse(any(item[0] == "gh" for item in map(json.loads, commands.read_text().splitlines())))
        source.write_bytes(payload)
        result = subprocess.run(command + ["--dry-run"], env=environment, text=True, capture_output=True)
        self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
        self.assertFalse((self.root / "created").exists())
        result = subprocess.run(command, env=environment, text=True, capture_output=True)
        self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
        uploaded = [item for item in map(json.loads, commands.read_text().splitlines()) if item[:3] == ["gh", "release", "create"]]
        self.assertEqual(len(uploaded), 1)
        self.assertEqual(set(uploaded[0][4:uploaded[0].index("--repo")]), {str(dist / name) for name in files} | {str(dist / (name + ".sha256")) for name in files})

    @unittest.skipIf(sys.platform == "win32", "the publisher requires Bash")
    def test_publisher_pushes_the_tag_with_its_own_branch_and_refuses_any_other(self):
        command, environment, commands, _, _ = self.publisher_fixture()
        for branch in ("feature", "release/1.2.4", "release/1.2", "release/v1.2.3"):
            commands.write_text("")
            result = subprocess.run(command, env={**environment, "FIXTURE_BRANCH": branch}, text=True, capture_output=True)
            with self.subTest(branch=branch):
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("main or release/1.2.3", result.stderr)
                self.assertEqual(self.publication_mutations(commands), [])
                self.assertFalse(any(item[0] == "gh" for item in map(json.loads, commands.read_text().splitlines())))
        for branch in ("main", "release/1.2.3"):
            commands.write_text("")
            (self.root / "created").unlink(missing_ok=True)
            result = subprocess.run(command, env={**environment, "FIXTURE_BRANCH": branch}, text=True, capture_output=True)
            with self.subTest(branch=branch):
                self.assertEqual(result.returncode, 0, result.stderr + result.stdout)
                pushes = [item for item in map(json.loads, commands.read_text().splitlines()) if item[0] == "git" and "push" in item]
                self.assertEqual(len(pushes), 1)
                self.assertEqual(pushes[0][pushes[0].index("push"):], ["push", "--atomic", "origin", branch, "v1.2.3-build.1"])

    @unittest.skipIf(sys.platform == "win32", "the publisher requires Bash")
    def test_numbered_publisher_refuses_missing_cohort_and_changed_legacy_alias(self):
        command, environment, commands, dist, _ = self.publisher_fixture()
        without = command[:-2]
        result = subprocess.run(without + ["--dry-run"], env=environment, text=True, capture_output=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("requires --cohort", result.stderr)
        alias = dist / "BetterPullReview-1.2.3-macos-universal.zip"
        for payload in (None, b"other cohort"):
            commands.write_text("")
            if payload is None:
                alias.unlink()
            else:
                alias.write_bytes(payload)
            result = subprocess.run(command + ["--dry-run"], env=environment, text=True, capture_output=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse(any(item[0] == "gh" for item in map(json.loads, commands.read_text().splitlines())))

    @unittest.skipIf(sys.platform == "win32", "the publisher requires Bash")
    def test_numbered_rc_requires_prerelease_and_uses_its_own_tag_and_source_url(self):
        command, environment, commands, _, _ = self.publisher_fixture()
        unflagged = [item for item in command if item != "--prerelease"]
        result = subprocess.run(unflagged, env=environment, text=True, capture_output=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("requires --prerelease", result.stderr)
        self.assertFalse(any(item[0] == "gh" for item in map(json.loads, commands.read_text().splitlines())))
        commands.write_text("")
        result = subprocess.run(command, env=environment, text=True, capture_output=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        calls = list(map(json.loads, commands.read_text().splitlines()))
        upload = next(item for item in calls if item[:3] == ["gh", "release", "create"])
        self.assertEqual(upload[3], "v1.2.3-build.1")
        self.assertIn("/releases/download/v1.2.3-build.1/", runtime.source_asset_url(self.info))
        self.assertNotIn("/releases/download/v1.2.3/", runtime.source_asset_url(self.info))
        commands.write_text("")
        retry = subprocess.run(command, env=environment, text=True, capture_output=True)
        self.assertNotEqual(retry.returncode, 0)
        self.assertIn("GitHub release already exists", retry.stderr)
        self.assertEqual(self.publication_mutations(commands), [])

    @unittest.skipIf(sys.platform == "win32", "the publisher requires Bash")
    def test_publication_requires_explicit_matching_visibility_and_origin(self):
        command, environment, commands, _, _ = self.publisher_fixture()
        for flags, settings, succeeds in [
            ([], {}, True),
            (["--public"], {"FIXTURE_VISIBILITY": "PUBLIC"}, True),
            ([], {"FIXTURE_VISIBILITY": "PUBLIC"}, False),
            (["--public"], {}, False),
            (["--public"], {"FIXTURE_VISIBILITY": "UNKNOWN"}, False),
            (["--public"], {"FIXTURE_REPO_QUERY_FAIL": "1"}, False),
            (["--public"], {"FIXTURE_VISIBILITY": "PUBLIC", "FIXTURE_REPOSITORY": "fixture/other"}, False),
            (["--public"], {"FIXTURE_VISIBILITY": "PUBLIC", "FIXTURE_PUSH_URL": "https://github.com/fixture/other.git"}, False),
            (["--public"], {"FIXTURE_VISIBILITY": "PUBLIC", "FIXTURE_PUSH_URL": "https://github.com/MikeMarcin/BetterPullReview.git\nhttps://github.com/fixture/other.git"}, False),
            (["--public"], {"FIXTURE_VISIBILITY": "PUBLIC", "FIXTURE_PUSH_URL": "git@github.com:MikeMarcin/BetterPullReview.git"}, True),
        ]:
            with self.subTest(flags=flags, settings=settings):
                commands.write_text("")
                result = subprocess.run(command + flags + ["--dry-run"], env={**environment, **settings}, text=True, capture_output=True)
                self.assertEqual(result.returncode == 0, succeeds, result.stdout + result.stderr)
                self.assertEqual(self.publication_mutations(commands), [])
                self.assertFalse((self.root / "created").exists())

    @unittest.skipIf(sys.platform == "win32", "the publisher requires Bash")
    def test_publication_rechecks_visibility_before_each_mutation(self):
        command, environment, commands, dist, files = self.publisher_fixture()
        for visibility, mutations in [("PUBLIC,PRIVATE", []), ("PUBLIC,PUBLIC,PRIVATE", ["tag", "push"]),
                                      ("PUBLIC", ["tag", "push", "release-create"])]:
            with self.subTest(visibility=visibility):
                commands.write_text("")
                result = subprocess.run(command + ["--public", "--prerelease"],
                                        env={**environment, "FIXTURE_VISIBILITY": visibility}, text=True, capture_output=True)
                self.assertEqual(result.returncode == 0, visibility == "PUBLIC", result.stdout + result.stderr)
                self.assertEqual(self.publication_mutations(commands), mutations)
        calls = list(map(json.loads, commands.read_text().splitlines()))
        upload = next(call for call in calls if call[:3] == ["gh", "release", "create"])
        self.assertEqual(set(upload[4:upload.index("--repo")]), {str(dist / name) for name in files} | {str(dist / (name + ".sha256")) for name in files})
        for flag in ("--verify-tag", "--prerelease", "--latest=false"):
            self.assertIn(flag, upload)
        self.assertTrue(any(call[0] == "git" and "--atomic" in call for call in calls))
        self.assertFalse(any(call[:3] == ["gh", "repo", "edit"] for call in calls))


@unittest.skipIf(sys.platform == "win32", "the macOS release command requires Bash")
class NumberedOutputTests(unittest.TestCase):
    def test_repeated_marketing_rc_paths_preserve_legacy_local_and_prior_cohort_bytes(self):
        with ContainedTemporaryDirectory() as temporary:
            root = Path(temporary)
            legacy = root / "build/releases/0.4.0"
            local = root / "build/releases/0.4.0-local"
            for directory, count in [(legacy, 15), (local, 8)]:
                directory.mkdir(parents=True)
                for index in range(count):
                    (directory / str(index)).write_bytes(f"immutable fixture {directory.name}/{index}".encode())
            def snapshot():
                return {str(path.relative_to(root)): runtime.digest(path) for path in root.rglob("*") if path.is_file()}
            before = snapshot()
            script = (ROOT / "tools/release.sh").read_text().split('[[ "$(uname -s)" == "Darwin" ]]', 1)[0]
            prefix = "\n".join("ROOT_DIR=" + shlex.quote(str(root)) if line.startswith("ROOT_DIR=") else line for line in script.splitlines())
            def select(number, output=""):
                harness = prefix + "\nPRESET=macos-release\nRELEASE_COHORT=checked-cohort\nASSET_VERSION=0.4.0-build." + str(number)
                harness += "\nOUTPUT_DIR=" + shlex.quote(output) + '\nselect_release_paths\nprintf "%s\\n%s\\n" "$BUILD_DIR" "$OUTPUT_DIR"\n'
                return subprocess.run(["bash", "-s"], input=harness, text=True, capture_output=True)
            first = select(1)
            self.assertEqual(first.returncode, 0, first.stderr)
            build, output = map(Path, first.stdout.splitlines())
            self.assertEqual(build, root / "build/macos-release-0.4.0-build.1")
            self.assertEqual(output, root / "build/releases/0.4.0-build.1")
            output.mkdir()
            (output / "sealed.zip").write_bytes(b"first cohort")
            sealed = snapshot()
            for result in (select(1), select(2, str(legacy)), select(2, str(local))):
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("output already exists", result.stderr)
                self.assertEqual(snapshot(), sealed)
            second = select(2)
            self.assertEqual(second.returncode, 0, second.stderr)
            self.assertIn("/build/releases/0.4.0-build.2", second.stdout)
            self.assertEqual({name: value for name, value in snapshot().items() if name in before}, before)


@unittest.skipIf(sys.platform == "win32", "the macOS release command requires Bash")
class RelocatedLaunchCommandTests(unittest.TestCase):
    def setUp(self):
        temporary = ContainedTemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.bundle = self.root / "relocated app" / "BetterPullReview.app"
        self.build = self.root / "release build"
        self.build.mkdir()
        self.qt = self.root / "producer Qt"
        config = self.qt / "lib/cmake/Qt6"
        config.mkdir(parents=True)
        (config / "Qt6Config.cmake").write_text("fixture configuration")
        self.cache = self.build / "CMakeCache.txt"
        self.cache.write_text("Qt6_DIR:PATH=" + str(config) + "\n")
        self.plugin = self.qt / "plugins/platforms/libqoffscreen.dylib"
        self.plugin.parent.mkdir(parents=True)
        self.plugin.write_bytes(b"pinned fixture plugin")
        for framework in ("QtCore", "QtGui"):
            image = self.bundle / ("Contents/Frameworks/" + framework + ".framework/Versions/A/" + framework)
            image.parent.mkdir(parents=True)
            image.write_bytes(b"packaged fixture framework")
        self.bin = self.root / "bin"
        self.bin.mkdir()
        self.calls = self.root / "tool-calls.jsonl"
        for name in ("ditto", "lipo", "otool", "install_name_tool", "codesign"):
            tool = self.bin / name
            tool.write_text("""#!/usr/bin/env python3
import json, os, shutil, sys
from pathlib import Path
name, args = Path(sys.argv[0]).name, sys.argv[1:]
with Path(os.environ['STUB_CALLS']).open('a') as output:
    output.write(json.dumps([name, *args]) + '\\n')
if name == 'lipo':
    sys.exit(int(os.environ.get('STUB_ARCH_STATUS', '0')))
if name == 'ditto':
    if os.environ.get('STUB_ESCAPE_CLONE'):
        Path(args[1]).symlink_to(args[0], target_is_directory=True)
    else:
        shutil.copytree(args[0], args[1], symlinks=True)
        if os.environ.get('STUB_CORRUPT_COPY'):
            (Path(args[1]) / 'Contents/MacOS/BetterPullReview').write_bytes(b'wrong copy')
elif name == 'otool' and '-L' in args:
    print(args[-1] + ':')
    for dependency in os.environ.get('STUB_DEPENDENCIES', '@rpath/QtCore.framework/Versions/A/QtCore;@rpath/QtGui.framework/Versions/A/QtGui;/usr/lib/libSystem.B.dylib').split(';'):
        print('    ' + dependency + ' (compatibility version 6.0.0, current version 6.12.0)')
elif name == 'otool':
    added = Path(args[-1] + '.rpath')
    rpath = os.environ.get('STUB_FINAL_RPATH', added.read_text()) if added.exists() else '/unrelated/producer/lib'
    print('cmd LC_RPATH\\ncmdsize 80\\npath ' + rpath + ' (offset 12)')
elif name == 'install_name_tool' and '-add_rpath' in args:
    Path(args[-1] + '.rpath').write_text(args[1])
elif name == 'codesign' and '--force' in args:
    target = Path(args[-1])
    signature = b'signed fixture copy'
    if target.is_dir():
        target /= 'Contents/MacOS/BetterPullReview'
        signature = b'# app sealed fixture\\n'
    with target.open('ab') as output:
        output.write(signature)
elif name == 'codesign' and '-d' in args:
    print('TeamIdentifier=' + os.environ.get('STUB_TEAM', 'YTQKP2V2A8'), file=sys.stderr)
""")
            tool.chmod(0o700)
        executable = self.bundle / "Contents" / "MacOS" / "BetterPullReview"
        executable.parent.mkdir(parents=True)
        executable.write_text("""#!/usr/bin/env python3
import json, os, sys
from pathlib import Path
Path(os.environ['STUB_CAPTURE']).write_text(json.dumps({
    'executable': str(Path(__file__)),
    'platform': os.environ.get('QT_QPA_PLATFORM'),
    'platform_path': os.environ.get('QT_QPA_PLATFORM_PLUGIN_PATH'),
    'plugin_path': os.environ.get('QT_PLUGIN_PATH'),
    'style': os.environ.get('QT_STYLE_OVERRIDE'),
    'home': os.environ.get('HOME'), 'argv': sys.argv[1:]}))
print(os.environ['STUB_MARKERS'])
if os.environ.get('STUB_CHANGE_ORIGINAL'):
    Path(os.environ['STUB_ORIGINAL']).write_bytes(b'changed delivery')
sys.exit(int(os.environ['STUB_STATUS']))
# signing fixture bytes follow as comments
""")
        executable.chmod(0o700)

    def launch(self, *, status=0, private=True, identity="com.gamecoretech.betterpullreview",
               prepare_only=False, overrides=None):
        script = (ROOT / "tools/release.sh").read_text()
        prefix, _ = script.split('[[ "$(uname -s)" == "Darwin" ]]', 1)
        prefix = "\n".join(
            "ROOT_DIR=" + shlex.quote(str(ROOT)) if line.startswith("ROOT_DIR=") else line
            for line in prefix.splitlines())
        profile = self.root / "isolated profile"
        capture = self.root / "command.json"
        markers = ("AUTOMATED_PROFILE_PRIVATE_OK\n" if private else "")
        markers += "NOTIFICATION_BUNDLE_IDENTITY:" + identity
        environment = dict(os.environ, QT_QPA_PLATFORM="cocoa", QT_STYLE_OVERRIDE="ambient-style",
                           QT_QPA_PLATFORM_PLUGIN_PATH="/ambient/platforms", QT_PLUGIN_PATH="/ambient/plugins",
                           PATH=str(self.bin) + os.pathsep + os.environ["PATH"], STUB_CALLS=str(self.calls),
                           STUB_ORIGINAL=str(self.bundle / "Contents/MacOS/BetterPullReview"),
                           STUB_CAPTURE=str(capture), STUB_MARKERS=markers, STUB_STATUS=str(status))
        environment.update(overrides or {})
        harness = prefix + "\nBUILD_DIR=" + shlex.quote(str(self.build))
        harness += "\nPREPARE_ONLY=" + ("1" if prepare_only else "0")
        harness += "\nverify_relocated_launch " + shlex.quote(str(self.bundle)) + " " + shlex.quote(str(profile)) + "\n"
        result = subprocess.run(["bash", "-s"], input=harness, env=environment,
                                text=True, capture_output=True)
        return result, json.loads(capture.read_text()) if capture.exists() else None, profile

    def test_actual_child_is_offscreen_with_isolated_home_and_unchanged_arguments(self):
        for status in (0, 1):
            with self.subTest(status=status):
                result, observed, profile = self.launch(status=status)
                self.assertEqual(result.returncode, 0, result.stderr)
                clone = Path(observed.pop("executable")).parents[2]
                self.assertTrue(clone.is_relative_to(profile))
                self.assertEqual(observed, {"platform": "offscreen", "style": None, "home": str(profile),
                                           "platform_path": None, "plugin_path": None,
                                           "argv": ["--self-test", "--automated-run-budget-ms", "8000"]})
                self.assertTrue(profile.is_dir())
                self.assertIn("Relocated offscreen assessment clone verified", result.stdout)
                self.assertIn("Delivered bundle unchanged after assessment", result.stdout)
                copied = clone / "Contents/PlugIns/platforms/libqoffscreen.dylib"
                self.assertEqual(self.plugin.read_bytes(), b"pinned fixture plugin")
                self.assertEqual(copied.read_bytes(), b"pinned fixture pluginsigned fixture copy")
                self.assertFalse((self.bundle / "Contents/PlugIns/platforms/libqoffscreen.dylib").exists())
                self.assertIn("source_sha256=" + hashlib.sha256(self.plugin.read_bytes()).hexdigest(), result.stdout)
                self.assertIn("signed_sha256=" + hashlib.sha256(copied.read_bytes()).hexdigest(), result.stdout)
                self.assertIn("architectures=arm64,x86_64; team=YTQKP2V2A8", result.stdout)
                calls = list(map(json.loads, self.calls.read_text().splitlines()))
                self.assertIn(["lipo", str(self.plugin.resolve()), "-verify_arch", "arm64", "x86_64"], calls)
                self.assertIn(["install_name_tool", "-delete_rpath", "/unrelated/producer/lib", str(copied)], calls)
                self.assertIn(["install_name_tool", "-add_rpath", str(clone / "Contents/Frameworks"), str(copied)], calls)
                self.assertIn(["codesign", "--force", "--timestamp", "--options", "runtime", "--sign",
                               "Developer ID Application: Michael Marcin (YTQKP2V2A8)", str(copied)], calls)
                self.assertIn(["codesign", "--verify", "--deep", "--strict", str(clone)], calls)
                self.assertIn(["codesign", "--verify", "--deep", "--strict", str(self.bundle)], calls)

    def test_missing_or_unbound_producer_qt_refuses_before_child_launch(self):
        for cache in (None, "Qt6_DIR:PATH=relative/Qt6\n", "Qt6_DIR:PATH=/missing/Qt6\n"):
            with self.subTest(cache=cache):
                if cache is None:
                    self.cache.unlink()
                else:
                    self.cache.write_text(cache)
                result, observed, _ = self.launch()
                self.assertNotEqual(result.returncode, 0)
                self.assertIsNone(observed)
                self.assertTrue(all(call[0] == "ditto" for call in map(json.loads, self.calls.read_text().splitlines())))

    def test_missing_producer_plugin_refuses_before_child_launch(self):
        self.plugin.unlink()
        result, observed, _ = self.launch()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("assessment plugin is absent", result.stderr)
        self.assertIsNone(observed)

    def test_incompatible_architecture_external_dependency_and_wrong_team_refuse(self):
        for overrides, diagnostic in (({"STUB_ARCH_STATUS": "1"}, "not universal"),
                                      ({"STUB_DEPENDENCIES": "/external/QtGui"}, "External assessment dependency"),
                                      ({"STUB_FINAL_RPATH": "/external/frameworks"}, "RPATH escapes"),
                                      ({"STUB_ESCAPE_CLONE": "1"}, "not a real bundle"),
                                      ({"STUB_CORRUPT_COPY": "1"}, "differs before resealing"),
                                      ({"STUB_TEAM": "OTHER"}, "signer does not match")):
            with self.subTest(overrides=overrides):
                result, observed, _ = self.launch(overrides=overrides)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(diagnostic, result.stderr)
                self.assertIsNone(observed)

    def test_missing_packaged_framework_refuses_before_child_launch(self):
        (self.bundle / "Contents/Frameworks/QtGui.framework/Versions/A/QtGui").unlink()
        result, observed, _ = self.launch()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("dependency is absent from the package", result.stderr)
        self.assertIsNone(observed)

    def test_prepare_only_uses_ad_hoc_assessment_copy(self):
        result, observed, profile = self.launch(prepare_only=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIsNotNone(observed)
        clone = Path(observed["executable"]).parents[2]
        calls = list(map(json.loads, self.calls.read_text().splitlines()))
        self.assertIn(["codesign", "--force", "--sign", "-", "--timestamp=none",
                       str(clone / "Contents/PlugIns/platforms/libqoffscreen.dylib")], calls)
        self.assertNotIn("Developer ID Application", self.calls.read_text())

    def test_original_delivery_mutation_is_refused_after_clone_launch(self):
        result, observed, _ = self.launch(overrides={"STUB_CHANGE_ORIGINAL": "1"})
        self.assertNotEqual(result.returncode, 0)
        self.assertIsNotNone(observed)
        self.assertIn("Delivered bundle changed during assessment", result.stderr)

    def test_private_profile_marker_remains_required(self):
        result, _, _ = self.launch(private=False)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("did not reach the composed launch probe", result.stderr)

    def test_production_bundle_identity_remains_required(self):
        result, _, _ = self.launch(identity="com.example.wrong")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("did not report the production bundle identity", result.stderr)

    def test_unexpected_child_failure_remains_refused(self):
        result, _, _ = self.launch(status=2)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("did not complete its launch probe (status 2)", result.stderr)


@unittest.skipIf(sys.platform == "win32", "the macOS release command requires Bash")
class NotaryCommandTests(unittest.TestCase):
    def submit(self, options=(), environment=None, status=0):
        script = (ROOT / "tools/release.sh").read_text()
        # Execute the real option parser and submit helper, with no build,
        # signing, Keychain access or network operation. Capture exact argv.
        prefix, body = script.split('[[ "$(uname -s)" == "Darwin" ]]', 1)
        prefix = "\n".join(
            "ROOT_DIR=" + shlex.quote(str(ROOT)) if line.startswith("ROOT_DIR=") else line
            for line in prefix.splitlines())
        calls = [line.strip() for line in body.splitlines()
                 if line.strip().startswith("notary_submit ")]
        self.assertEqual(calls, ['notary_submit "${NOTARY_ZIP}"', 'notary_submit "${DMG_PATH}"'])
        self.assertNotIn("xcrun notarytool submit", body)
        harness = prefix + '\nxcrun() { printf \'%s\\0\' "$@"; return "$STUB_STATUS"; }\n'
        harness += 'NOTARY_ZIP="/fixture with spaces/app notary.zip"\nDMG_PATH="/fixture with spaces/release.dmg"\n'
        harness += "\n".join(calls) + "\n"
        env = {key: value for key, value in os.environ.items()
               if key not in ("APPLE_NOTARY_PROFILE", "APPLE_NOTARY_KEYCHAIN")}
        env.update(environment or {})
        env["STUB_STATUS"] = str(status)
        result = subprocess.run(["bash", "-s", "--", *options], input=harness,
                                env=env, text=True, capture_output=True)
        return result, result.stdout.rstrip("\0").split("\0") if result.stdout else []

    def expected(self, profile="BetterPullReview-notary", keychain=None):
        commands = []
        for artifact in ("/fixture with spaces/app notary.zip", "/fixture with spaces/release.dmg"):
            commands += ["notarytool", "submit", artifact, "--keychain-profile", profile]
            if keychain is not None:
                commands += ["--keychain", keychain]
            commands += ["--wait"]
        return commands

    def test_default_submissions_preserve_implicit_keychain(self):
        result, argv = self.submit()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(argv, self.expected())

    def test_environment_and_cli_preserve_paths_and_cli_precedence(self):
        env = {"APPLE_NOTARY_PROFILE": "environment profile", "APPLE_NOTARY_KEYCHAIN": "/fixture keychains/env login.keychain-db"}
        result, argv = self.submit(environment=env)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(argv, self.expected(env["APPLE_NOTARY_PROFILE"], env["APPLE_NOTARY_KEYCHAIN"]))
        result, argv = self.submit(("--notary-profile", "chosen profile", "--notary-keychain", "/chosen keychain/login.keychain-db"), env)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(argv, self.expected("chosen profile", "/chosen keychain/login.keychain-db"))

    def test_missing_or_empty_keychain_argument_refuses_before_submission(self):
        for options, message in ((["--notary-keychain"], "requires a value"),
                                 (["--notary-keychain", ""], "requires a nonempty path")):
            with self.subTest(options=options):
                result, argv = self.submit(options)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(message, result.stderr)
                self.assertEqual(argv, [])

    def test_submission_failure_stops_the_workflow(self):
        result, argv = self.submit(status=69)
        self.assertEqual(result.returncode, 69)
        self.assertEqual(argv, self.expected()[:6])


@unittest.skipIf(sys.platform == "win32", "the macOS release command requires Bash")
class ReleaseBuildDirectoryTests(unittest.TestCase):
    def select(self, root, arguments):
        prefix = (ROOT / "tools/release.sh").read_text().split('[[ "$(uname -s)" == "Darwin" ]]', 1)[0]
        harness = prefix + "\nROOT_DIR=" + shlex.quote(str(root))
        harness += '\nPRESET=macos-release\nASSET_VERSION=0.4.1-build.3\nRELEASE_COHORT=/fixture/cohort.json\n'
        harness += 'select_release_paths\nprintf "%s\\n%s\\n" "$BUILD_DIR" "$OUTPUT_DIR"\n'
        return subprocess.run(["bash", "-s", "--", *arguments], input=harness, text=True, capture_output=True)

    def test_existing_graph_reuses_its_paths_and_keeps_new_artifact_directory(self):
        with ContainedTemporaryDirectory(prefix="bpr-release-graph-") as temporary:
            root = Path(temporary).resolve()
            graph = root / "build" / "warm graph"
            graph.mkdir(parents=True)
            (graph / "CMakeCache.txt").write_text("CMAKE_HOME_DIRECTORY:INTERNAL=" + str(root) + "\n")
            result = self.select(root, ["--build-dir", str(graph)])
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stdout.splitlines(), [str(graph.resolve()), str(root / "build/releases/0.4.1-build.3")])
            result = self.select(root, [])
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stdout.splitlines()[0], str(root / "build/macos-release-0.4.1-build.3"))

    def test_foreign_missing_relative_and_escaped_graphs_are_refused(self):
        with ContainedTemporaryDirectory(prefix="bpr-release-graph-") as temporary:
            root = Path(temporary).resolve()
            graph = root / "build" / "warm"
            graph.mkdir(parents=True)
            cache = graph / "CMakeCache.txt"
            for content in (None, "CMAKE_HOME_DIRECTORY:INTERNAL=/another/source\n"):
                if content is not None:
                    cache.write_text(content)
                result = self.select(root, ["--build-dir", str(graph)])
                self.assertNotEqual(result.returncode, 0)
            outside = root / "outside"
            outside.mkdir()
            (outside / "CMakeCache.txt").write_text("CMAKE_HOME_DIRECTORY:INTERNAL=" + str(root) + "\n")
            alias = root / "build" / "escaped"
            alias.symlink_to(outside, target_is_directory=True)
            for path in ("build/warm", str(root / "absent"), str(outside), str(alias)):
                result = self.select(root, ["--build-dir", path])
                self.assertNotEqual(result.returncode, 0, path)
            for arguments in (["--build-dir"], ["--build-dir", ""]):
                self.assertNotEqual(self.select(root, arguments).returncode, 0)


@unittest.skipIf(sys.platform == "win32", "the macOS release command requires Bash")
class ReleasePhaseOrderTests(unittest.TestCase):
    def course(self, options=(), failed_phase="", cohort=True):
        script = (ROOT / "tools/release.sh").read_text()
        prefix = script.split('[[ "$(uname -s)" == "Darwin" ]]', 1)[0]
        start = script.index('cd "${ROOT_DIR}"\ninitialize_phase_diagnostics')
        end = script.index('[[ -d "${APP_PATH}" ]]', start)
        with ContainedTemporaryDirectory() as temporary:
            harness = prefix + "\nROOT_DIR=" + shlex.quote(temporary)
            harness += "\nFAIL_PHASE=" + shlex.quote(failed_phase)
            if cohort:
                harness += '\nRELEASE_COHORT="/cohort"\nRELEASE_PRODUCER="mac"'
            harness += r'''
PRESET="macos-release${VARIANT:+-${VARIANT}}"
BUILD_DIR="$ROOT_DIR/build/$PRESET"
PHASE_LEDGER="/private ledger/phases.jsonl"
PHASE_CONTEXT="/private ledger/context.json"
initialize_phase_diagnostics() { :; }
record_phase() {
    printf 'phase:%s\n' "$*"
    if [[ "$1" == "$FAIL_PHASE" ]]; then return 17; fi
}
python3() {
    printf 'suite:%s\n' "$*"
    if [[ "$*" == *"$FAIL_PHASE"* && -n "$FAIL_PHASE" ]]; then return 19; fi
}
'''
            harness += script[start:end]
            return subprocess.run(["bash", "-s", "--", *options], input=harness, capture_output=True, text=True)

    def test_local_preparation_configures_without_a_release_cohort(self):
        result = self.course(["--prepare-only", "--skip-tests"], cohort=False)
        self.assertEqual(result.returncode, 0, result.stderr)
        phases = [row for row in result.stdout.splitlines() if row.startswith("phase:")]
        self.assertEqual(len(phases), 2)
        self.assertIn("configure-distribution cmake --preset macos-release -B ", phases[0])
        self.assertNotIn("-DBPR_RELEASE_", phases[0])
        self.assertIn("build-distribution cmake --build ", phases[1])

    def test_source_validation_forwards_scope_and_regressions_without_native_work(self):
        script = (ROOT / "tools/release.sh").read_text()
        prefix = script.split('[[ "$(uname -s)" == "Darwin" ]]', 1)[0]
        for options in (["--test-profile", "comprehensive"], ["--test-scope", "routine"],
                        ["--test-scope", "incremental", "--test-regressions", "^patch$", "--test-heavy-group", "process-recovery"],
                        ["--skip-tests"]):
            with self.subTest(options=options):
                harness = prefix + '\npython3() { printf "request:%s\\n" "$*"; }\nvalidate_qualification_request\n'
                result = subprocess.run(["bash", "-s", "--", *options], input=harness, capture_output=True, text=True)
                self.assertEqual(result.returncode, 0, result.stderr)
                if "--skip-tests" in options:
                    self.assertEqual(result.stdout, "")
                else:
                    self.assertIn("--validate-request", result.stdout)
                    self.assertNotIn("--preset", result.stdout)
                    if "incremental" in options:
                        self.assertIn("--include-tests-regex ^patch$", result.stdout)
                        self.assertIn("--heavy-group process-recovery", result.stdout)

    def test_every_local_graph_precedes_qualification_and_variants_are_preserved(self):
        for variant in ("", "agent-free", "agent-free-automation-off"):
            for profile in ("normal", "comprehensive"):
                with self.subTest(variant=variant, profile=profile):
                    options = ["--test-profile", profile, "--test-scope", "routine", "--test-heavy-group", "device-lifecycle"]
                    if variant:
                        options += ["--variant", variant]
                    result = self.course(options)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    rows = [line for line in result.stdout.splitlines() if line.startswith(("phase:", "suite:"))]
                    self.assertEqual([line.split()[0] for line in rows[:6]], ["phase:" + phase for phase in
                        ("configure-release", "build-release", "configure-debug", "build-debug", "configure-distribution", "build-distribution")])
                    self.assertEqual(len(rows), 10)
                    self.assertIn("--preset macos-release" + ("-" + variant if variant else ""), rows[4])
                    self.assertIn("-DBPR_RELEASE_COHORT=/cohort -DBPR_RELEASE_PRODUCER=mac", rows[4])
                    self.assertIn("--preset qualification-release --profile risk-preflight", rows[6])
                    self.assertIn("--preset dev --profile risk-preflight", rows[7])
                    self.assertIn("--preset qualification-release --profile " + profile, rows[8])
                    self.assertIn("--preset dev --profile " + ("comprehensive" if profile == "comprehensive" else "debug-residual"), rows[9])
                    for row in rows[6:]:
                        self.assertIn("--jobs 4 --phase-ledger /private ledger/phases.jsonl --phase-context /private ledger/context.json", row)
                    for row in rows[6:8]:
                        self.assertNotIn("--heavy-group", row)
                        self.assertNotIn("--change-scope", row)
                    for row in rows[8:]:
                        self.assertIn("--heavy-group device-lifecycle", row)
                    for position in (6, 7, 8, 9):
                        self.assertEqual("--omit-debug-timings" in rows[position], position in (7, 9))

    def test_build_failure_stops_without_running_suites_or_later_builds(self):
        phases = ("configure-release", "build-release", "configure-debug", "build-debug", "configure-distribution", "build-distribution")
        for index, phase in enumerate(phases):
            with self.subTest(phase=phase):
                result = self.course(failed_phase=phase)
                self.assertEqual(result.returncode, 17)
                self.assertNotIn("suite:", result.stdout)
                self.assertEqual(sum(line.startswith("phase:") for line in result.stdout.splitlines()), index + 1)

    def test_failure_reports_remain_bound_to_their_release_or_debug_lane(self):
        with ContainedTemporaryDirectory() as temporary:
            release, debug = Path(temporary) / "release.json", Path(temporary) / "debug.json"
            release.write_text("{}")
            debug.write_text("{}")
            result = self.course(["--test-failures-first", str(release), "--debug-failures-first", str(debug)])
            self.assertEqual(result.returncode, 0, result.stderr)
            rows = [row for row in result.stdout.splitlines() if row.startswith("suite:")]
            self.assertTrue(all("--failures-first" not in row for row in rows[:2]))
            rows = rows[2:]
            self.assertIn("--failures-first " + str(release), rows[0])
            self.assertNotIn(str(debug), rows[0])
            self.assertIn("--failures-first " + str(debug), rows[1])
            self.assertNotIn(str(release), rows[1])

    def test_either_preflight_failure_stops_before_long_qualification(self):
        for preset in ("qualification-release", "dev"):
            with self.subTest(preset=preset):
                result = self.course(failed_phase="--preset " + preset + " --profile risk-preflight")
                self.assertEqual(result.returncode, 19, result.stderr)
                suites = [line for line in result.stdout.splitlines() if line.startswith("suite:")]
                self.assertEqual(len(suites), 2)
                self.assertTrue(all("--profile risk-preflight" in line for line in suites))

    def test_skip_tests_keeps_only_distribution_builds(self):
        result = self.course(["--skip-tests"])
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertNotIn("suite:", result.stdout)
        self.assertEqual(sum(line.startswith("phase:") for line in result.stdout.splitlines()), 2)
        self.assertIn("phase:build-distribution", result.stdout)


class ReleaseProfileAdmissionTests(unittest.TestCase):
    @unittest.skipUnless(sys.platform == "darwin", "native macOS release entrypoint")
    def test_invalid_groups_scopes_and_regex_refuse_before_credentials_or_build(self):
        version = re.search(r"project\([^)]*\bVERSION\s+(\d+\.\d+\.\d+)", (ROOT / "CMakeLists.txt").read_text(), re.S).group(1)
        diagnostics = ROOT / "build/release-diagnostics"
        before = set(diagnostics.glob("*"))
        for arguments, message in ((["--test-scope", "routine", "--test-heavy-group", "typo"], "Unknown heavy group"),
                                   (["--test-scope", "routine", "--test-scope", "ui"], "Routine cannot hide"),
                                   (["--test-scope", "incremental", "--test-regressions", "["], "Invalid test selection")):
            with self.subTest(arguments=arguments):
                result = subprocess.run(["bash", str(ROOT / "tools/release.sh"), "--version", version,
                                         "--prepare-only", "--allow-dirty", *arguments], capture_output=True, text=True)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(message, result.stderr)
                self.assertNotIn("Building", result.stdout)
                self.assertEqual(set(diagnostics.glob("*")), before)

    @unittest.skipUnless(sys.platform == "darwin", "native macOS release entrypoint")
    def test_missing_scope_or_patch_regressions_refuses_before_work(self):
        for arguments in ([], ["--test-scope", "incremental"], ["--test-scope", "qt"]):
            with self.subTest(arguments=arguments):
                result = subprocess.run(["bash", str(ROOT / "tools/release.sh"), "--version", "0.3.1", "--prepare-only", *arguments], capture_output=True, text=True)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("comprehensive", result.stderr)
                self.assertNotIn("Building", result.stdout)
                self.assertNotIn("Codesigning identity", result.stderr)


if __name__ == "__main__":
    unittest.main(testRunner=SkipReportingTestRunner)
