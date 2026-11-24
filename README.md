<<<<<<< HEAD
# Momentum
=======
# Momentum

A ranked desktop fitness tracker. You train at the gym or at home, every set earns XP, and you climb a
55-tier ladder from **Wood I** to **Black Crystal VII**. Every exercise animation, league emblem, trophy,
medal and the avatar is a 3D render: Blender/Cycles drives a rigged character with the app's own motion
data (see [tools/render](tools/render/README.md)). The live effects, such as glow, sparkles, muscle
highlights and the skeleton overlay, are drawn on top with QPainter.

Built with **Qt 6 Widgets, C++17 and a C99 pose-maths module**, SQLite through Qt SQL, and CMake.

```
Momentum --demo            # creates the demo profile and opens the app
user: alex   password: momentum123
```

---

## Decisions (one line each)

| Topic | Decision |
|---|---|
| UI technology | Qt Widgets + QPainter rather than QML. One renderer draws the UI, the PNG rank card and the offscreen tests, with no scene-graph or GPU requirement. |
| Art | Pre-rendered in Blender (Cycles) from scripts in `tools/render`: exercise clips as 12 fps JPEG frames with crossfade, emblems, trophies and medals as transparent PNGs, and the avatar as shading plus a body-part mask that is tinted live. The QPainter versions remain as a fallback. |
| Typography | Inter and Inter Display (OFL), bundled and subset to Latin plus Romanian, so every platform renders the same. |
| Brand | The official crimson skull-and-dumbbell badge (`assets/brand/logo.png`) is the app icon, sidebar lockup, splash and rank-card mark. The UI accent is the badge's crimson. League colours stay gold, silver and so on. |
| Phone layout | One codebase. Below 820 px wide (any phone, or a narrow desktop window) the sidebar becomes a bottom tab bar, side-by-side columns stack, forms put labels above fields, and the long pages scroll (`adaptive::` in `widgets/fx.h`). |
| Android | Qt for Android 6.8 (arm64). `.github/workflows/android.yml` builds and signs an APK on every push. Passwords use PBKDF2 there because libsodium isn't bundled. |
| Static screens | Qt Designer `.ui` files: login, dashboard, trophy room, leaderboard, settings. Data-heavy screens (builder, live workout, profile) are built in code. |
| Qt version | Qt 6.4 is the minimum (Ubuntu 24.04 ships 6.4.2); 6.6+ is recommended. |
| State machines | QStateMachine moved to Qt SCXML in Qt 6, so transitions use `QSequentialAnimationGroup` / `QVariantAnimation` instead. |
| Password hashing | libsodium **Argon2id** (`crypto_pwhash_str`, libsodium ≥ 1.0.18 pinned in CMake). Without libsodium the fallback is PBKDF2-SHA256 with 600k rounds. |
| XP scale | Raw work score × 0.1, so one XP is roughly 10 kg·reps of equivalent work and Black Crystal VII (about 1.9 M XP) takes years. |
| Ladder size | 55 tiers: 7 each for Wood, Bronze, Silver and Gold; 5 each for Platinum and Diamond; one each for Master, Grandmaster, Elite, Legend and Mythic; 5 Obsidian; 7 Black Crystal. |
| Decay | 0.5 %/day after a 14-day grace period. The first 3 decay days can't demote you (shield), and decay stops after 60 days. |
| Database threading | SQLite runs on a worker `QThread` (`DbExecutor`). The UI receives `QFuture`s and continues with `.then(this, …)`. |
| Sync | `ISyncBackend` interface. It ships with a local-folder backend that writes rank cards to a folder you can share over LAN, Dropbox or OneDrive. |
| Charts | Qt Charts is optional; a built-in line chart is drawn when it is missing. |
| Sound | Qt Multimedia is optional. Cues are synthesised WAVs and can be overridden with files in `<data>/sounds`. |

---

## Features

**Training**
- Workout builder: drag and drop, templates, gym and home modes, progressive-overload suggestions and a warm-up plan.
- Live workout:
  - rep counter (manual, or counted from the animation), hold timer for timed moves
  - form rating from 1–5 stars, rest timer ring with audio cues
  - crash-safe autosave: an interrupted workout is offered for resume at the next sign-in
- Summary: XP breakdown, quests and trophies earned, cool-down suggestions, rank card export.

**Exercises**
- 30 animated exercises, 3D-rendered with real equipment (bumper plates, bench and rack, cable tower, leg press…). Each preview has:
  - side/front toggle, play/pause, 0.5×/1×/1.5× speed and a scrub bar
  - primary and secondary muscle highlights and a skeleton overlay
- Animations come from a keyframed `PoseLibrary` solved by the C module: forward kinematics, two-bone IK, and feet/hands/root anchors.
  The same solved motion drives the Blender render, so rep counting and timing match the clips.
- Exercise packs can be imported as JSON (format below).

**Programs and progress**
- Training programs: Starter Full Body, Strength 5×5, Push / Pull / Legs and Home Bodyweight. The dashboard
  lines up today's session ("Start today's workout"), and finishing it advances the rotation.
- Per-exercise progress in the exercise preview: best estimated 1RM (Epley), heaviest set, best session
  volume and a trend chart. Bodyweight moves track reps, holds track seconds.
- Personal records appear on the workout summary (est. 1RM, heaviest set, volume, reps).
- Plate calculator for barbell lifts (20 / 15 / 10 kg bars, competition plate colours).

**Ranks and rewards**
- 55 leagues, each with its own palette, emblem, trophy and aura. Emblems animate (spin, bob, sparkles; embers from Elite upward).
- 77 trophies: one per league plus 22 achievements. They animate in the trophy room with a turntable on hover, a shimmer and an unlock burst.
- Daily quests (3) and weekly quests (2); a streak with freeze tokens; a 3-day decay shield.
- Rank-up banner, trophy-unlock overlay with confetti, XP particles and an animated ladder.

**Avatar**
- Evolves with your league: muscle definition, aura, and outfits and poses that unlock.
- Customisation: skin tone (10), height 150–210 cm, weight 45–150 kg (body shape follows BMI), outfit (9) with its sleeve cut, and fabric colour. Each is tinted live onto the 3D render.
- Six rendered poses that unlock with your league. They crossfade when changed. Idle breathing and a celebration hop.

**Accounts and social**
- Multiple profiles per computer, each with a password.
- `.fitprofile` import/export to move a profile between computers. Import asks for that profile's password.
- Leaderboard with friends: add a friend from their shared rank card and compare head to head.
- Rank card PNG export (1200×630). Data export to CSV and JSON.

**Body**
- Measurements with charts, history, and a training heatmap.

**Phone (Android)**
- Bottom tab bar, stacked layouts, swipe left or right between the main tabs, and touch-sized controls.
- Daily reminder as a system notification (AlarmManager), skipped on days you've trained. Asks for the
  Android 13+ notification permission.
- Vibration on counted reps, logged sets, rest over, PRs, trophies and rank-ups. The screen stays awake
  during a workout.
- Finger scrolling with kinetic flick (QScroller), and Back returns to Home.
- Store kit in `docs/play-store/`: icon, feature graphic, 1080×2160 screenshots, listing text and privacy
  policy.

**App**
- Dark, light and high-contrast themes; text size 85–150 %; reduce-motion switch; keyboard shortcuts (Ctrl+1…8, Space / + / − / F in the live view).
- English and Romanian, switchable at runtime.
- Tray reminder, idle screensaver showing your rank card, onboarding wizard.

---

## Ranking formula

```
exerciseScore = reps × sets × weightEquivalentKg × difficultyMultiplier × formBonus
    weightEquivalentKg   = loadKg + bodyweightKg × bodyweightFactor     (push-up 0.64, pull-up 1.0, …)
    formBonus            = 0.8 + 0.1 × (stars − 1)                      (1★ ×0.8 … 5★ ×1.2, unrated ×1.0)
    timed moves          : reps = seconds held

sessionXP = Σ exerciseScore × streakMultiplier × consistencyBonus × 0.1
    streakMultiplier     = 1 + 0.01 × min(streakDays, 30)               (max ×1.30)
    consistencyBonus     = 1 + 0.25 × min(1, activeDaysInLast28 / 16)   (max ×1.25 at 4 days/week)

League threshold  T(i) = round(500 × (1.12^i − 1) / 0.12, to 10 XP)      i = 0 … 54
Decay             0.5 %/day of rank XP after 14 inactive days; days 15–17 can't demote; stops after day 74
Freeze tokens     start with 1, +1 every 7-day streak milestone, max 3; a token covers one missed day
```

| Category | Multiplier | Why |
|---|---|---|
| Compound | 1.50 | multi-joint, heaviest systemic load |
| Isolation | 1.00 | single-joint baseline |
| Bodyweight | 1.20 | load is body mass, harder to scale |
| Cardio | 0.80 | high reps, low load per rep |
| Mobility | 0.60 | recovery work, still rewarded |

An exercise can override its category multiplier with `"difficulty"` in its JSON.

---

## Architecture

```
┌──────────────────────────────────────────────────────────────────────────────┐
│ app/      MainWindow (sidebar, AnimatedStack, overlays, tray, shortcuts)     │
│ pages/    Login+Onboarding · Dashboard · Builder · Live · Summary · Library  │
│           Ladder · Trophy room · Leaderboard · Profile/Avatar · Settings     │
│ ui/       Qt Designer .ui files for the static screens                       │
├──────────────────────────────────────────────────────────────────────────────┤
│ widgets/  AnimClock · ParticleSystem · RippleButton · ResponsiveGrid (12 col)│
│           XpBar · StreakRing · Heatmap · RigPlayer · Emblem/Trophy/Avatar    │
│ theme/    ThemeTokens (dark / light / high-contrast) → QSS + palette         │
├──────────────────────────────────────────────────────────────────────────────┤
│ services/ AppContext · AccountService · WorkoutService · RankingService      │
│           SyncService(ISyncBackend) · Exporter · SoundService · Settings     │
│           DbExecutor ──QFuture──▶ worker QThread ──▶ Database                │
├──────────────────────────────────────────────────────────────────────────────┤
│ assets_proc/  logo · emblems · trophies · figure · avatar · rig renderer     │
│ core/     Leagues · RankingEngine · ExerciseCatalog · PoseLibrary            │
│           Achievements · Quests · Progression · models                       │
│ db/       Database (Qt SQL, SQLite WAL) + schema.sql                         │
├──────────────────────────────────────────────────────────────────────────────┤
│ c_math/   rig_interp.c  — extern "C": easing, rig_interp_bone, pose          │
│           interpolation, FK, two-bone IK, orthographic projection            │
└──────────────────────────────────────────────────────────────────────────────┘
```

Each layer depends only on the layers below it. `core`, `db` and `c_math` don't link Qt Widgets, so the
ranking and database tests run headless.

```
Momentum/
├── CMakeLists.txt
├── README.md
├── src/
│   ├── main.cpp              CLI: --demo, --db, --export-assets, --screenshots
│   ├── app/                  main window, demo seeding, asset export
│   ├── pages/                one file per screen family
│   ├── ui/                   login.ui dashboard.ui trophyroom.ui leaderboard.ui settings.ui
│   ├── widgets/              animated UI kit
│   ├── theme/                design tokens + generated style sheet
│   ├── services/             application services, threading, sync, export, sound
│   ├── assets_proc/          rendered-art loaders (clips, emblems, trophies, avatar) + QPainter effects/fallbacks
│   ├── core/                 domain model and rules
│   ├── db/                   SQLite access + schema
│   └── c_math/               C99 rig solver
├── translations/momentum_ro.ts
├── tests/                    tst_ranking  tst_database  tst_rig  tst_ui
├── assets/                   rendered art (rigs/, art/) and bundled fonts, embedded as Qt resources
├── tools/gallery.cpp         renders every asset to PNG contact sheets for review
├── tools/rigexport.cpp       solved exercise motion → JSON for the render pipeline
├── tools/render/             Blender scripts: exercise clips, emblems, trophies, medals, avatar
└── docs/screenshots/         generated by `Momentum --screenshots docs/screenshots`
```

---

## Building

### Linux (Ubuntu 24.04 / Debian 13)

```bash
sudo apt install build-essential cmake ninja-build pkg-config libgl1-mesa-dev \
     qt6-base-dev qt6-base-dev-tools libqt6sql6-sqlite qt6-svg-dev \
     qt6-tools-dev qt6-tools-dev-tools qt6-l10n-tools libsodium-dev \
     qt6-charts-dev qt6-multimedia-dev          # last two are optional

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/Momentum --demo
```

On Fedora: `qt6-qtbase-devel qt6-qtsvg-devel qt6-qttools-devel qt6-qtcharts-devel qt6-qtmultimedia-devel libsodium-devel`.

### Android (via GitHub Actions)

1. Push the repository to GitHub. The **Android APK** workflow runs automatically, or you can start it
   from *Actions → Android APK → Run workflow*.
2. Open the finished run and download **Momentum-android-arm64** from *Artifacts*. Unzip it and install
   `Momentum.apk` on the phone (allow "install unknown apps" for your browser or file manager).
3. Without secrets, the APK is signed with a throwaway key, which is fine for sideloading. For Google Play,
   add the `ANDROID_KEYSTORE_BASE64`, `ANDROID_KEYSTORE_PASSWORD`, `ANDROID_KEY_ALIAS` and
   `ANDROID_KEY_PASSWORD` repository secrets. Upload builds must keep the same key.

Package id `app.momentum.fitness`, min SDK 28 (Android 9), target SDK 34. Both are set in `CMakeLists.txt`
(`QT_ANDROID_*`). The launcher icons in `android/res` are generated from the brand badge.

Local build, with the Qt for Android kit and NDK r26b installed:

```bash
cmake -S . -B build-android -G Ninja -DCMAKE_TOOLCHAIN_FILE=$QT_ANDROID/lib/cmake/Qt6/qt.toolchain.cmake \
      -DQT_HOST_PATH=$QT_DESKTOP -DANDROID_SDK_ROOT=$ANDROID_SDK_ROOT -DANDROID_NDK_ROOT=$ANDROID_NDK_ROOT \
      -DMOMENTUM_BUILD_TESTS=OFF -DMOMENTUM_BUILD_TOOLS=OFF -DMOMENTUM_USE_SODIUM=OFF
cmake --build build-android --target apk
```

### Windows 10/11 (MSVC 2022)

1. Install Qt 6.6 or newer with the **Qt online installer**. Choose MSVC 2019/2022 64-bit; Qt Charts and
   Qt Multimedia are optional.
2. Install libsodium with vcpkg:
   ```powershell
   git clone https://github.com/microsoft/vcpkg C:\vcpkg
   C:\vcpkg\bootstrap-vcpkg.bat
   C:\vcpkg\vcpkg install libsodium:x64-windows
   ```
3. Configure and build from a *x64 Native Tools* prompt:
   ```powershell
   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release ^
         -DCMAKE_PREFIX_PATH=C:\Qt\6.8.0\msvc2022_64 ^
         -DCMAKE_TOOLCHAIN_FILE=C:\vcpkg\scripts\buildsystems\vcpkg.cmake
   cmake --build build
   ctest --test-dir build --output-on-failure
   C:\Qt\6.8.0\msvc2022_64\bin\windeployqt.exe build\Momentum.exe
   build\Momentum.exe --demo
   ```

If libsodium is not found, CMake prints a warning and passwords use PBKDF2. You can also turn it off
explicitly with `-DMOMENTUM_USE_SODIUM=OFF`. Other options: `MOMENTUM_BUILD_TESTS`, `MOMENTUM_BUILD_TOOLS`.

---

## Usage

| Command | What it does |
|---|---|
| `Momentum` | Normal start: splash screen, then login. The first run opens the onboarding wizard. |
| `Momentum --demo` | Also creates **alex / momentum123**: about 10 weeks of history, measurements and 3 friends, Gold VII. |
| `Momentum --db file.db` | Use a different database file. |
| `Momentum --export-assets <dir>` | Writes the logo (PNG, ICO, SVG), app icons, all 55 emblems, all 77 trophies and a sample rank card. |
| `Momentum --screenshots <dir>` | Scripted tour that saves one PNG per screen (works with `QT_QPA_PLATFORM=offscreen`). |
| `Momentum --window-size 412x915` | Start at a given size. Phone sizes show the mobile layout (combine with `--screenshots`). |
| `momentum_gallery <dir>` | Contact sheets of the logo, emblems, trophies, avatars, faces and exercise rigs. |

Data folder: `~/.local/share/Momentum` (Linux), `%LOCALAPPDATA%\Momentum` (Windows). It holds the
database, the sync folder (`sync/`) and optional sound overrides (`sounds/`).

### Screenshots

`docs/screenshots/` was produced by `--screenshots` and is not used by the app:

01 login (profile picker with live avatars) · 02 dashboard · 03 exercise library · 04 workout builder ·
05 rank ladder · 06 trophy room · 07 leaderboard head-to-head · 08 avatar editor · 09 settings ·
10 live workout (side view, muscle highlight) · 11 summary · 12 rank-up banner · 13 trophy unlock ·
14 screensaver rank card · 15 light theme · 16 high-contrast theme.

`docs/screenshots/phone/` shows the same tour at 412×915: bottom tab bar, stacked layouts, and the 3D
clip above the set controls. Generate it with `Momentum --window-size 412x915 --screenshots <dir>`.

---

## Exercise packs (JSON plugins)

Use **Settings → Import exercises (JSON)** to load a pack. **Save template…** writes a starting file.

```json
{
  "momentumExercises": 1,
  "exercises": [
    {
      "slug": "goblet_squat",
      "name": "Goblet Squat",
      "category": "compound",          // compound | isolation | bodyweight | cardio | mobility
      "mode": "both",                  // gym | home | both
      "primary": ["quads", "glutes"],
      "secondary": ["abs", "lower_back"],
      "weighted": true,
      "timed": false,                  // true → reps are seconds
      "bodyweightFactor": 0.0,         // share of bodyweight moved (push-up 0.64, pull-up 1.0)
      "difficulty": 0,                 // 0 = use the category multiplier, else 0.1–3.0
      "defaultSets": 3, "defaultReps": 10, "defaultWeightKg": 16, "weightStepKg": 2,
      "pose": "barbell_squat",         // any PoseLibrary id; unknown ids fall back to an idle loop
      "description": "Hold a dumbbell at the chest and sit between your heels."
    }
  ]
}
```

Muscle keys: `chest lats traps front_delts side_delts rear_delts biceps triceps forearms abs obliques
lower_back glutes quads hamstrings calves cardio`. Invalid entries are rejected with a message naming the
field. A pack can't overwrite a built-in slug.

---

## Adding a new animation (PoseLibrary)

Animations are keyframes of a `RigPose` (joint angles in degrees, positions in metres). They live in
`src/core/poselibrary.cpp`, and the C solver turns each sampled pose into a skeleton.

```cpp
add("goblet_squat",               // pose id, referenced by "pose" in the exercise JSON
    2.8f,                          // loop length in seconds
    ROOT_IKL | RIG_IK_ARMS,        // anchor + IK: legs keep the feet planted, arms reach handX/handY
    RigProp::DumbbellTwoHand,      // prop drawn with the figure
    RIG_VIEW_SIDE,                 // default camera
    {
        key(0.00f, pose([](RigPose &p) { rootedLegs(p, 0.0f, 0.92f, 4); p.handX = 0.18f; p.handY = 1.32f; }),
            RIG_EASE_IN_OUT_CUBIC),
        key(0.45f, pose([](RigPose &p) { rootedLegs(p, -0.10f, 0.50f, 18); p.handX = 0.12f; p.handY = 0.95f; })),
        key(0.55f, pose([](RigPose &p) { rootedLegs(p, -0.10f, 0.50f, 18); p.handX = 0.12f; p.handY = 0.95f; }),
            RIG_EASE_IN_OUT_CUBIC),
    });                            // the loop returns to key 0 automatically
```

Checklist:
1. Feet stay planted. With `RIG_IK_LEGS` the solver keeps `footX/footY` fixed and bends the knees.
2. Render it with `momentum_gallery` and look at `rigs.png` from both views.
3. Run `ctest`. `tst_rig` checks that every built-in exercise has a rig and that IK keeps planted feet planted.

---

## Tests

| Test | Covers |
|---|---|
| `tst_ranking` | Thresholds, league lookup, difficulty table, form bonus, score formula (bodyweight and timed), session multipliers, streaks and freeze tokens, decay (grace, shield, cap), quests, achievements, overload suggestions |
| `tst_database` | Schema, profile CRUD, one-time catalogue seeding, session round trip, XP ledger, idempotent quest claims, trophies, measurements, friends and drafts, custom exercises can't shadow built-ins |
| `tst_rig` | C solver: easing, bone interpolation and wrap-around, IK reach, feet/hands anchors, planted feet with leg IK, every built-in exercise has a rig |
| `tst_ui` | Real `MainWindow` driven by window-level mouse events: click into the login form, sign in, open every page from the sidebar, Ctrl+2 |

`ctest --test-dir build` runs all four headless (the offscreen platform is set per test).

---

## Accessibility

- Buttons have text labels and tooltips. Drawn widgets (logo, emblems, trophies, avatar, XP bar, streak ring, heatmap, rest timer, exercise preview) set accessible names.
- The focus ring is always visible; after navigation, focus moves into the new page.
- High-contrast theme; text scales 85–150 %.
- Reduce motion turns off idle animations, page slides and background particles.
- Colour is never the only signal: locked items carry a padlock, and quest progress has text.
>>>>>>> 1b817d9 (Initial commit: Momentum Qt 6 fitness tracker)
