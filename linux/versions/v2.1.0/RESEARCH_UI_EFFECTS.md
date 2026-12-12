# Widget Apps & Visual Effects Research (v2.0.0 Planning)

## Part 1: 20 Widget Apps & Desktop Customization Engines (Menus, UI/UX & Options)

1. **Rainmeter (Windows)** — Tray manager + "Manage" window with skin tree on the left, coordinates (`X`/`Y`), load order (`Z-pos`), transparency, click-through, and live "Refresh" / "Edit" buttons.
2. **KWGT (Android)** — Layer-based WYSIWYG editor: live preview canvas on top, tabbed bottom inspector (`Items`, `Background`, `Layer`, `Touch`, `Globals`) where every item has its own independent FX, Paint, and Position tabs.
3. **KLWP (Android)** — Same Kustom architecture as KWGT but full-screen wallpaper-wide: separates **Background**, **Layer**, **Animation** (scroll/gyro/time triggers), and **Touch** per element.
4. **Widgy (macOS / iOS)** — Native 3-pane studio: left layer hierarchy tree, center live preview, right property inspector with per-layer Effects (blur, shadow, blend mode, clip).
5. **Widgetsmith (iOS / macOS)** — Preset-first gallery with clean "Customize" drill-down: Font, Tint Color, Background Color, Border Color, and Timed Rules (show different widget by time of day).
6. **Wallpaper Engine (Windows / macOS / Android)** — Tile gallery on left + right-hand live property sidebar (Playback FPS, Color Scheme, Alignment, Pause on Fullscreen/Maximized, Audio/Mouse reactivity, Per-Monitor/Workspace profiles).
7. **Lively Wallpaper (Windows)** — Clean grid gallery + top control bar + per-wallpaper "Customize" drawer with real-time sliders that update the desktop immediately.
8. **Conky (Linux)** — Config-driven desktop overlay: ultra-low resource usage, custom fonts, alignment, `own_window_argb_value`, Lua Cairo gauges/rings, and inline color tags.
9. **Eww (ElKowar's Wacky Widgets, Linux)** — Reactive Yuck + SCSS widgets: supports CSS-like box shadows, gradients, border-radius, transitions, and dynamic polling/listening variables.
10. **Waybar (Linux Wayland)** — JSON module list (`modules-left`, `modules-center`, `modules-right`) + `style.css` where every module has independent padding, border, background, and hover states.
11. **Polybar (Linux X11)** — INI sections per bar & module with format strings, ramp icons (0%–100% color/icon steps), underline/overline thickness, and IPC click/scroll actions.
12. **AGS (Aylur's GTK Shell, Linux)** — TypeScript + GTK + CSS widget framework with reactive services (Hyprland, Network, Battery, Audio) and hot-reload CSS styling.
13. **Quickshell (Linux)** — QtQuick/QML-based desktop shell & widget engine: GPU-accelerated QML shaders, Gaussian blur, drop shadows, and smooth spring animations.
14. **Übersicht (macOS)** — Web-tech desktop widgets positioned via CSS (`top`, `left`, `transform`) with an instant hot-reload menu bar toggle.
15. **GeekTool (macOS)** — Simple floating inspector window ("Geeklets") for Shell, Image, and File widgets with drag-and-drop desktop positioning, font picker, and refresh interval.
16. **BeWidgets (Windows)** — Minimalist card-based widget manager: Time, Date, Weather, Finance, Photos—each with independent Corner Radius, Opacity, Blur, and Accent Color.
17. **XWidget (Windows)** — Visual designer with drag-drop components (Gauges, Clocks, Weather, Bars) and a right-side Property Grid (every visual attribute editable numerically or via picker).
18. **DeskScapes (Windows)** — Video/animated wallpaper manager with built-in **Effects** tab (Blur, Sepia, Grayscale, Hue Shift, Speed, Opacity) stackable via checkboxes.
19. **MangoHud (Linux)** — Gaming/system telemetry overlay: clean toggleable metrics (CPU, GPU, VRAM, RAM, Frametime graph, Network), customizable horizontal/vertical layout, font size, background alpha, and color thresholds.
20. **MyDockFinder (Windows)** — Dock + desktop widget suite with live-preview preferences: blur intensity, icon reflection, animation curve/duration, and per-element glow.

---

## Part 2: 20 Visual Effect Websites, Libraries & Shaders

1. **Aceternity UI** (`aceternity.com`) — Liquid Glass refraction, Spotlight beams, 3D tilt cards, and animated gradient borders.
2. **Magic UI** (`magicui.design`) — Animated beam borders, shimmering text, neon gradient cards, and particle fields.
3. **UIverse** (`uiverse.io`) — Thousands of pure CSS neon buttons, glowing borders, glass cards, and futuristic gauges.
4. **React Bits** (`reactbits.dev`) — Drop-in kinetic text effects (glitch, blur-in, shiny text, split-text) and interactive backgrounds.
5. **CodePen** (`codepen.io`) — Single-file CSS/Canvas/WebGL experiments for neon tubes, water caustics, and frosted glass.
6. **Codrops** (`tympanus.net/codrops`) — WebGL liquid/water displacement transitions, kinetic typography, and refraction shaders.
7. **Shadertoy** (`shadertoy.com`) — GPU GLSL fragment shaders for realistic ocean water, ray-marched neon, plasma, and fluid sims.
8. **ShaderGradient** (`shadergradient.co`) — Interactive 3D flowing mesh gradients with grain, speed, and color stops.
9. **Vanta.js** (`vantajs.com`) — Real-time 3D animated wave, fog, net, and ring backgrounds.
10. **Three.js Water** (`threejs.org`) — Planar water reflections, normal-map ripples, and specular highlights.
11. **PixiJS Filters** (`pixijs.com`) — 2D displacement maps, shockwave ripples, CRT/glitch, bloom, and drop-shadow filters.
12. **Glassmorphism.com / CSS.glass** — Frosted glass tuning (`blur`, `transparency`, `saturation`, `outline`).
13. **Animista** (`animista.net`) — Keyframe presets for text flicker, neon pulse, jello, and entrance transitions.
14. **Motion.dev** (`motion.dev`) — Physics-based spring animations and smooth layout transitions.
15. **LottieFiles** (`lottiefiles.com`) — Vector micro-animations for icons, gauges, and weather/system states.
16. **Bennett Feely Clippy** (`bennettfeely.com/clippy`) — Custom polygon/shape masks for non-rectangular widget frames.
17. **CSS-Tricks** (`css-tricks.com`) — Multi-layered `text-shadow` neon tubes, gradient-clipped text, and blend-mode recipes.
18. **Josh W. Comeau** (`joshwcomeau.com`) — Layered realistic shadows, fluid gradients, and crisp micro-interactions.
19. **Hover.css** (`ianlunn.github.io/Hover`) — Tactile border-glow, underline-reveal, and sweep-to-right hover transitions.
20. **SVG Filter Studio / Yoksel** — `<feTurbulence>` + `<feDisplacementMap>` liquid/water distortion and `<feGaussianBlur>` bloom pipelines.

---

## Part 3: Key UI/UX Takeaways for Our Next Major Version (`v2.0.0`)

1. **Live Desktop Sync (Instant Preview):** Any slider, color, font, or checkbox change in the GUI should immediately signal `live_wallpaper_widgets` (via local socket / file watch) so you see the exact result on your desktop in real time—no clicking "Save & Restart" every time.
2. **Stackable Multi-Effect Checkboxes (Not Single Dropdowns):**
   - Separate **Box Effects**, **Text Effects**, and **Bar/Ring Effects** into independent **checkbox lists** so you can combine 5–10 effects at once (e.g., *Glass Frosted* + *Neon Border* + *Drop Shadow* on a box, AND *Neon Glow* + *Outline* + *Gradient* on its text).
   - Each checked effect reveals its **own** dedicated parameters (independent color, glow radius/blur, intensity, speed, angle).
3. **Clearer 3-Column Studio Layout (inspired by Widgy / Wallpaper Engine / KWGT):**
   - **Left Sidebar:** Clean navigation (`Wallpapers`, `Workspaces 0–9`, `Widgets`, `Downloader`, `Hotkeys & Settings`).
   - **Center:** Focused settings for the selected item (no giant cluttered grids).
   - **Per-Element Sub-Tabs:** `Position & Size`, `Box Style & FX`, `Text Style & FX`, `Bars/Rings & FX`, `Behavior`.
