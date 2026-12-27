#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
skill="${ICON_DESIGN_SKILL:-$root/.agents/skills/icon-design}"
if [[ -z "${ICON_DESIGN_SKILL:-}" && ! -f "$skill/scripts/icons.py" ]]; then
    skill="$root/../AgentSkills/skills/icon-design"
fi
if [[ ! -f "$skill/scripts/icons.py" ]]; then
    echo 'Set ICON_DESIGN_SKILL to the icon-design package in your AgentSkills checkout.' >&2
    exit 2
fi
exec uv run --script "$skill/scripts/icons.py" "$root/packaging/icons/icon-design.json" "$@"
