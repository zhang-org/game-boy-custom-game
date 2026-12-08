# 0126: All five icons in Onion's menu, with a scroll bar

Date: 2026-12-08 · Status: decided (Adam) · Replaces [0121](0121-settings-visible.md).

- **The Recents tab is on again**, on new cards too. Adam likes it, and nothing gets hidden.
- **A small scroll bar shows there is more.** Onion shows four icons at a time, so Settings, the fifth, was easy to miss. Under the selected icon are now all five in small, with yours in a white frame and an arrow on each side that has more.
- `tools/miyoo/scroll-icons.sh` draws the bar into the theme's icons; `make-card.sh` runs it (it needs ffmpeg). The theme's art isn't ours, so the changed pictures stay out of this repo.
- `make-card.ps1` doesn't draw the bar yet: a card made on Windows works, without the bar.
