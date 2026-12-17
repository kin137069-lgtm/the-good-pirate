# TGP iOS shell (phase 28)
UIKit + CAMetalLayer shell: AC4ViewController (bake overlay, settings,
touch layout), AC4Settings (Auto/Low2GB/Medium/High presets, RAM
auto-detect, persisted), AC4Input (touch+GCController -> DIK/mouse
state shapes; bootshims wiring is follow-up), AC4Perf (phys_footprint
vs cap + FPS from Present counter, ac4-perf.log), AC4Game (boot glue:
bundle game/ read-only, Documents/save writes, AppSupport archive+logs,
first-launch bake from bundled pipeline_keys.bin when present).
Build: xcodegen generate (project.yml), unsigned. CI file local only
(.github/workflows/ios.yml) — not pushed; Hamza decides repo.
Shell-only build (no game data/chunks) launches UI and refuses boot.
