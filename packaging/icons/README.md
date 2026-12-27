# Application icon

`better_pull_review.svg` is the canonical editable vector source for the
BetterPullReview application icon. It retains the owner-supplied wave artwork
inside a platform-appropriate rounded mask and optical safe area. The tracked
PNG family supplies the Qt runtime resource and Linux desktop sizes; the ICO is
embedded in the Windows executable; and the ICNS is copied into the macOS
application bundle.

The Linux desktop file uses the stable application ID
`io.github.MikeMarcin.BetterPullReview`. A future Linux package must install it
under `share/applications`, install the SVG under
`share/icons/hicolor/scalable/apps` with that application ID, and install the
tracked PNGs into the matching fixed-size `hicolor` directories. Those install
rules remain part of RFC-BPR-0014 rather than being implied by the presence of
the assets.

Run these commands from the repository root with uv and the AgentSkills
`icon-design` package. The script looks for a project installation or a
sibling AgentSkills checkout. Set `ICON_DESIGN_SKILL` to the package directory
to use another location.

```sh
packaging/icons/generate_app_icons.sh
packaging/icons/generate_app_icons.sh --check
```

`icon-design.json` maps the SVG to each platform size. The pinned resvg
renderer handles the wave filters. The Mac asset keeps the 128, 256 and 512
point slots at both scales so Finder can downsample without adding a gray
backing at 1×. Verify the resulting bundle on macOS at 16 and 32 points.
