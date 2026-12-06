# BetterPullReview: cpp-architecture-rules

- Entry point: `scripts/verify_architecture_boundaries.py --root . --gate
  architecture|core` (CTest rows `architecture_boundaries` and
  `core_dependency_boundary`, target `check_boundaries`). It refuses (exit 2)
  an engine whose files are not the payload `.mask.lock.json` pins.
- Rules: `scripts/architecture_boundaries/`. `core.py` is the core gate;
  `arch_*.py` are the architecture gate in its order. They are a faithful
  port of the former CMake gates, so they read through `gate.py`'s
  CMake-command layer and match with `cmake_dialect.py`'s CMake regex
  dialect. A rule that ignores comments or literals reads an engine view
  through `g.view(path, name)` (`code`, `code_compact`, `bare`); raw-text
  rules read `g.read(path)`. The former CMake comment stripping survives only
  as the contract's `BPR_BOUNDARY_CHECKER=legacy-views` control
  (`tests/scripts/boundary_legacy_views.py`).
- Contracts: `tests/scripts/architecture_boundary_tests.py` and
  `tests/scripts/core_boundary_tests.py`, in process through
  `tests/scripts/boundary_checker_support.py`; their full runs fail on a rule
  no case fires unless `tests/scripts/boundary_rule_coverage.py` exempts it
  with a reason. Dialect vectors: `tests/scripts/cmake_dialect_tests.py`.
- `tests/AGENTS.md` states what a new rule needs.
