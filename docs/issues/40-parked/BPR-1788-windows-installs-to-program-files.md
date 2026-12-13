---
schema: "implement-rfc.card.v1"
id: "BPR-1788"
title: "The Windows installer offers Just me or Everyone"
status: "Parked"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-1788--BPR-1788--bd4960d1d771.json", "kind": "feature", "found_by": "owner chat, 2026-10-27", "related_rfcs": ["RFC-BPR-0014"], "milestone_plan": {"id": "release-preparation-20261115", "path": "docs/rfcs/plans/release-preparation-20261115/milestone-plan.json"}, "prior_scope_acceptance": [{"criterion": "AC1", "outcome": "pass", "revision": "db73e634db9d43b9995ffac1b3b5e4f5140e6cbc", "evidence": {"kind": "command", "detail": "tests/scripts/package_runtime_tests.py (31 tests OK): perMachine scope, ProgramFiles64Folder, install directory BetterPullReview, no LocalAppDataFolder; the remembered directory is read and written under the same HKLM key; the HKCU per-user search and its launch condition are present."}}, {"criterion": "AC2", "outcome": "pending", "revision": "db73e634db9d43b9995ffac1b3b5e4f5140e6cbc", "evidence": {"kind": "command", "detail": "Not run: a native Windows MSI build (windows-app-release, package.py --generator WIX) and install as an ordinary user with UAC approval, landing in C:\\Program Files\\BetterPullReview, plus the refusal with an old per-user copy present. No Windows build host was reachable from this session."}}], "mandate_revision": "release-prep-20261115-r2"}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "b1c20df1cf97d517e99e2bfc5352d558d4bc475a", "evidence": {"kind": "command", "detail": "Exact committed source: package_runtime_tests.py 34 tests OK (1 Linux-only skip); native_release_tests.py NativeReleaseTests 23 tests OK; actual CPack template adaptation and changed-template refusal, authored pre-cost choice, context-aware registry/shortcut/upgrade search; production driver fixture accepts legacy/dual prior MSI, refuses invalid prior and everyone-only/missing-default new MSI, preserves exact floor binding. verify_documentation.py DOCUMENTATION_OK. These are source/fixture checks, not native MSI compilation or installation."}}, {"criterion": "AC2", "outcome": "pending", "revision": "19acbfd0cb028cc6494214f7b01b76c60409d54b", "evidence": {"kind": "artifact", "detail": "Full 0.5.2 build 92 and 0.5.5 build 151 Windows MSIs passed ICE105 and the dual-scope table checks. See docs/verification/BPR-1788-installer-tables.json for both full source revisions and hashes. Standard-user installation, distinct administrator approval, upgrades, repair, scope change and uninstall with data retention remain pending."}}]
parked_on: "human-review"
---

# BPR-1788: The Windows installer offers Just me or Everyone

## Owner amendment, 2026-11-15

The owner replaces the everyone-only choice with a choice at installation time:
current user or everyone. For the default: “Do whatever is the standard normal
behavior.” Microsoft recommends a per-user fresh default for a dual-purpose
MSI. Just me installs under `%LOCALAPPDATA%\Programs\BetterPullReview` without
elevation; Everyone installs under `%ProgramFiles%\BetterPullReview` with UAC.
Both choices must be available to a standard user. An existing installation's
scope and directory are preserved; changing scope requires uninstall/reinstall.
The [preparation inventory](../../development/release-preparation-20261115.md)
records the source/native boundary and outstanding platform work.

## Request

The owner, 2026-10-27, verbatim:

> The windows installer is trying to install BPR to users app data local
> programs. That's dumb it should install to program files like a normal
> window application

## Grounded behavior before

`packaging/Install.cmake` set `CPACK_WIX_INSTALL_SCOPE perUser`,
`CPACK_WIX_ROOT_FOLDER_ID LocalAppDataFolder` and the directory
`Programs/BetterPullReview`, so the MSI installed to
`%LOCALAPPDATA%\Programs\BetterPullReview`. `packaging/windows/InstallRoot.xml`
remembered a custom directory under HKCU. No Windows code depends on that
location; only macOS has an update helper.

## Previous implementation (2026-10-27)

- Per-machine scope, `ProgramFiles64Folder`, directory `BetterPullReview`:
  `C:\Program Files\BetterPullReview`. Installing asks for administrator
  approval, as a normal Windows application does.
- The remembered directory is read and written under HKLM, so repair and
  uninstall find a custom location.
- An MSI cannot upgrade a product across install scopes. When the installing
  user still has a per-user copy from an earlier package (its HKCU value is
  present), the installer stops and asks for it to be uninstalled from
  Settings, Apps, instead of leaving two installations. The upgrade GUID is
  unchanged.
- The maintainers' packaging guide and `packaging/README.md` say so.

## Acceptance

- AC1: package configuration, native scope dialog, directory restoration,
  registry and Start menu use the dual-context route. Focused checks cover
  fresh default, both scopes, preserving old scope/custom directory, refusal
  when both markers exist, and source/documentation consistency.
- AC2 (pending): build with native CMake/WiX and validate MSI tables/ICE105;
  install as an ordinary Windows user in each scope (Just me without UAC,
  Everyone with credential/consent approval); verify Start menu/registry,
  same-scope old per-user/per-machine upgrades, custom-directory repair and
  uninstall, scope-change uninstall/reinstall, and no user-data removal.

## Not verified

- Previous source-only acceptance evidence in metadata.prior_scope_acceptance describes the October
  everyone-only implementation. It is historical and does not accept this
  amendment. The [native authoring fixture](../../development/windows-installer-native-authoring-20261115.md)
  compiled and passed ICE105 with the production settings. The full packages
  were subsequently checked below. UAC and product installation remain open.

## Verification and execution record

Source milestone `installer-choice-source` completed at
`b1c20df1cf97d517e99e2bfc5352d558d4bc475a`; native acceptance remains open. [Handoff](../_checkpoints/BPR-1788/handoff.md) retains the
exact source, evidence, helper limitations and next eligible work. The
frontend-design desktop skill was loaded for the native scope dialog.

Native authoring correction `bf995128013b34dfa456468e2d2a832e00c3feb4` removes the two duplicate
property declarations found by the actual Windows compiler. The maintained
regression and the original-source negative control both ran natively. This
partial evidence leaves AC2 pending for the real application package and
ordinary-user installation course.


## Full MSI recheck on 2026-12-13

On JaegAW, I compared each SHA-256 and source commit with the package
provenance and release metadata. WiX 5.0.2 validated ICE105 on isolated
copies of 0.5.2 build 92 and 0.5.5 build 151. The Windows Installer API
opened each database read-only. The [compiled scope rows and identities](../../verification/BPR-1788-installer-tables.json)
cover ten tables and the summary. Fresh scope is user. Both choices are
present before costing. Both registry searches, directory restoration,
the conflicting-marker refusal and the context-sensitive registry and
shortcut targets are present. The inventoried scope rows outside Property
match. UpgradeCode is the same and ProductCode differs. Build 92 is an older
test package. The immediate predecessor of build 151 was build 111.

The wizard `d7a86489-d3bb-4192-9bcf-21694cfb352c`
at `/Users/jaeger/.attended-review-state/bpr-native-accounts-20261213.ysy05o8c/installer/state`
is active to identify a disposable Windows system with a standard user
and separate administrator. Both packages and their checksums are staged
on JaegAW. No installer was launched. Keep AC2 pending through the
installation, upgrade, repair, scope-change and removal checks above.
