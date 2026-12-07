# Changelog

## [Unreleased]

### Added

- `"slide": false` on a scene: a page change is a cut, with no slide and no rise. For scenes with tabs of their own and for small processors.

### Fixed

- A lit glass answers touches at night. With a night whose `"awake"` level is under 100, the layer that takes the touch which wakes a resting glass stayed in the way all night, so from the night's first minute nothing on the page could be tapped: every touch only "woke" a glass that was already awake. It now takes a touch only while the glass is resting, off or switched off. Seen on a Waveshare 4 inch panel, whose buttons stopped at 22:30.
- Date labels update when the displayed date changes, eliminating repeated partial refreshes on e-paper. Clocks still update each minute.
