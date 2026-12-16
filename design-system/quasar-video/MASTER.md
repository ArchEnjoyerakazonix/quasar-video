# Quasar Video — Master Design System (Apple Liquid Glass × Style Dictionary)

Synthesized from `ui-ux-pro-max` (`liquid-glass`, `Minimalism & Swiss Style`, `ux` motion/focus rules) and the unpacked `Design/` architecture specifications (`Style Dictionary` 3-tier tokens, `Tokens Studio`, `Radix UI` accessible finite-state primitives, `W3C WCAG 2.2`).

## 1. Visual Philosophy
- **Cinema-First Restraint (Apple TV+ / QuickTime X / IINA)**: Content owns 100% of the canvas. Controls never span edge-to-edge as opaque bars; they float as compact optical glass capsules (`maxWidth: 660px`) with generous breathing room around the frame corners.
- **Real Optical Vibrancy (Liquid Glass)**: Floating HUD surfaces sample and blur the live `libmpv` framebuffer underneath (`ShaderEffectSource` + GPU `MultiEffect` blur + subtle saturation lift), layered beneath a calibrated dark vibrancy tint (`rgba(16, 18, 24, 0.66)`), a `1px` top specular rim highlight (`rgba(255, 255, 255, 0.16)`), and an ambient drop shadow.
- **Borderless macOS Sidebar**: Eliminate visual noise from competing outlines. Group controls inside subtle inset wells (`rgba(255, 255, 255, 0.055)`), using an animated sliding segmented control and hierarchical typography rather than boxes-inside-boxes.
- **Judicious Accent Discipline**: Primary transport controls (`Play/Pause`, `Prev/Next`, `±10s`) use pure high-contrast white filled glyphs (`FILL: 1` on `Material Symbols Rounded`). The wallpaper-derived accent color is reserved strictly for semantic state: active lesson indicator, timeline progress, completion rings, and non-default modifiers (e.g., `1.5×` speed, active A–B loop).

## 2. Three-Tier Token Architecture (Style Dictionary Pattern)
- **Tier 1 — Core Primitives**: Raw neutral obsidian ramp (`#050608`..`#262B38`), alpha white luminance scale (`0.04`..`0.96`), Apple semantic status hues (`#32D74B`, `#FF9F0A`, `#FF453A`), `cwal` dynamic seed.
- **Tier 2 — Semantic Roles**: `bgCanvas`, `sidebarBg`, `surfaceWell`, `surfaceHover`, `surfaceActive`, `glassTint`, `popoverTint`, `rimLight`, `rimSubtle`, `divider`, `textPrimary` (>=16:1), `textSecondary` (>=7.5:1), `textMuted` (>=4.6:1 WCAG AA), `accent`, `accentSoft`, `accentRing`.
- **Tier 3 — Component Tokens**:
  - Typography: `Google Sans Flex` / `Adwaita Sans` with OpenType tabular figures (`"tnum": 1`) for zero-jitter timecodes; `Material Symbols Rounded` with variable `FILL` (1 for active/transport, 0 for secondary chrome) and optical `wght` (`350–500`).
  - Motion (`exit-faster-than-enter`): Enter `210ms OutQuint`, Exit `130ms InQuad`, Micro-hover `110ms OutCubic`, Linear `0ms` for continuous playback progress.
  - Radii: `8px` compact pills/wells, `11px` sidebar rows, `16px` popovers, `22px` floating HUD capsules.
