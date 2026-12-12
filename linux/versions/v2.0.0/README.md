# v2.0.0 — Changes & Bug Fixes

## Changes
- Added modular [`EffectRenderer`](../../src/EffectRenderer.hpp) with independent stackable `EffectStack` configs (`box_fx`, `text_fx`, `bar_fx`) so multiple effects can be checked simultaneously on Boxes, Text, and Bars/Rings.
- Added **real Frosted Glass Blur** (blurs the live wallpaper behind each widget + specular highlight), **vector `QPainterPath` Neon Glow** (multi-pass bloom + white-hot core + optional pulse), **Animated Water Waves**, **Lightning Arcs**, **Vector Outline**, **Angled Gradient**, **Drop Shadow**, and **Chromatic RGB Split**.
- Added **Live Desktop Sync** (`QFileSystemWatcher` + 60ms debounce in `WallpaperWindow`, plus `Live Desktop Sync` toggle in the Studio GUI) so slider/color/checkbox changes update the live wallpaper immediately without restarting.
- Rebuilt `companion_gui.py` into a **Sidebar Studio** (`Gtk.StackSidebar`) with 5 clean sections and 5 widget sub-tabs (`Position & Box`, `Box FX`, `Text & Text FX`, `Bars & Rings FX`, `Widget Options`).
- Archived `v1.3.1` and `v2.0.0` into `linux/versions/`.

## Bug Fixes
- Fixed single-effect dropdown limitation where Box, Text, and Bar/Ring effects couldn't be stacked or customized independently.
- Fixed Frosted Glass previously rendering a flat gradient instead of blurring the actual wallpaper behind the widget.
- Fixed flat cluttered widget tab by splitting into focused sub-tabs with `Gtk.StackSidebar` navigation.
