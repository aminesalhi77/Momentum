# Google Play listing: Momentum

**App name** (30 max): Momentum – Ranked Fitness

**Short description** (80 max):
Train with a coach for every move, earn XP from every set and climb 55 leagues.

**Category:** Health & Fitness · **Tags:** workout tracker, gym, home workout, strength training

**Full description** (4,000 max):

Every rep counts. Every rank is earned.

Momentum turns your training into a ranked climb. Log your sets, earn XP and rise through 55 leagues from Wood I to Black Crystal VII.

🏋️ A COACH FOR EVERY MOVE
• Every exercise demonstrated by an animated coach with real equipment: barbells, dumbbells, bench, rack, pull-up and dip stations, cable tower, leg press and more
• Worked muscles highlighted, slow motion, front and side views
• Rest timer that shows what's up next, with optional voice cues that lower your music instead of stopping it
• Gym and home (bodyweight) workouts, filtered by muscle group

📈 PROGRESS YOU CAN SEE
• Estimated one-rep max, heaviest set and best volume for every exercise, with trend charts
• Personal records called out the moment you hit them
• Progressive-overload suggestions, warm-ups and cool-downs
• Plate calculator for barbell lifts

📅 FOLLOW A PROGRAM
• Starter Full Body, Strength 5×5, Push / Pull / Legs and Home Bodyweight
• Answer four quick questions and get a program that fits you
• Quick start: today's workout, ready in one tap
• Rest day? A 6-minute recovery stretch keeps your streak alive

🏆 RANK UP
• 55 league badges, 77 trophies and achievement medals
• Daily and weekly quests, a streak calendar and freeze tokens
• 8-week seasons with exclusive rewards; your league never resets
• Rank-up celebrations, story cards to share and a shareable rank card
• Home-screen widget with your streak and today's workout

🧍 YOUR PORTRAIT
• Humans, animals and creatures, with face shaping (eyes, brows, nose, cheeks, jaw), hair, beards, hats, glasses, face paint and animated backgrounds
• New items unlock as you climb the leagues

📸 PROGRESS PHOTOS
• Private before/after photos compared side by side with your weight, kept on your phone

🔒 PRIVATE BY DESIGN
• No sign-up to start, no ads, no tracking. Your data stays on your phone.
• Optional account (Google, Discord or e-mail) for cloud backup and online friends
• Daily training reminders you control

**What's new:** a new animated coach; no login at launch; portraits with face shaping and animated backgrounds; glowing trophies; seasons; streak calendar; rest screen with up-next; story cards; progress photos; home-screen widget; optional cloud account with online friends; Romanian.

## Data safety form (answers)
Builds **without** the Supabase secrets: Data collected **None**, Data shared **None**.

Builds **with** cloud accounts (optional, only if the user signs in):
- Collected: **Personal info → Email address** (account management); **Health & fitness → Fitness info**
  (rank card: league, XP, streak; and the backup the user uploads) (app functionality); **Personal info → Name** (display name, shown to friends).
- Optional: yes, the app works without signing in. Encrypted in transit: yes (HTTPS). Users can request deletion: yes (see the privacy policy).
- Shared with third parties: **None** (Supabase is a service provider processing data for us).
- Progress photos and everything else stay on the device. Profile passwords are hashed (PBKDF2) on device.

## Assets in this folder
- `icon-512.png`: hi-res icon (512×512)
- `feature-graphic-1024x500.png`: feature graphic
- `screenshots/`: 8 phone screenshots, 1080×2160 (2:1, within Play's limits): dashboard, library, live workout with the coach, portrait editor, trophies, trophy unlock, leaderboard, summary

Regenerate the raw screens with:
`MOMENTUM_PHONE_PREVIEW=1 QT_SCALE_FACTOR=2 Momentum --demo --window-size 540x1080 --screenshots <dir>`
