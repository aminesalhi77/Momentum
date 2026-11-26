# Cloud accounts — setup (about 15 minutes, free tier is enough)

Momentum works fully offline. The cloud account (Profile → Account) adds three things:
**sign in with Google, Discord or e-mail**, **backup / restore** of your profile, and
**online friends** on the leaderboard (add friends by their 8-character friend code).

Until the two secrets below are set, the cloud buttons are greyed out and the app behaves exactly as before.

## 1. Create the Supabase project
1. Sign up at <https://supabase.com> → **New project** (any region near your players).
2. **SQL Editor → New query**, paste `supabase/schema.sql`, press **Run**.
3. **Project Settings → API**: copy the **Project URL** and the **anon public** key.
   (The anon key is meant to ship inside apps; row-level security in the schema protects the data.
   Never put the `service_role` key in the app.)

## 2. Allow the app's sign-in redirect
**Authentication → URL Configuration → Redirect URLs**, add:
```
momentum://auth-callback
http://127.0.0.1:*/auth-callback
```
(The first is for the phone, the second for the desktop build.)

## 3. Turn on the providers
**Authentication → Providers**
- **Email**: on by default. Keep "Confirm email" on if you want verified addresses.
- **Google**: create an OAuth client (type *Web application*) in Google Cloud Console → Credentials.
  Authorised redirect URI: `https://<your-project>.supabase.co/auth/v1/callback`. Paste the client ID and secret into Supabase.
- **Discord**: <https://discord.com/developers/applications> → New application → OAuth2.
  Redirect: `https://<your-project>.supabase.co/auth/v1/callback`. Paste the client ID and secret into Supabase.

## 4. Give the build the keys
GitHub → your repo → **Settings → Secrets and variables → Actions → New repository secret**:

| Secret | Value |
|---|---|
| `SUPABASE_URL` | `https://<your-project>.supabase.co` |
| `SUPABASE_ANON_KEY` | the anon public key |

Re-run the Android workflow. Desktop builds: pass
`-DMOMENTUM_SUPABASE_URL=… -DMOMENTUM_SUPABASE_ANON_KEY=…` to CMake.

## How it fits together
- **Sign in**: Google/Discord open the browser (OAuth with PKCE); Supabase sends the browser back to
  `momentum://auth-callback`, which Android hands to the app. E-mail accounts sign in directly.
- **Backup**: Profile → Account → *Back up now* uploads the same JSON as *Export profile*. *Restore*
  adds the latest backup as its own profile (nothing is overwritten). The server keeps the 10 newest.
- **Friends**: while signed in, your rank card is published after each workout. *Add a friend*
  (enter their code) links you both; the leaderboard's *Refresh friends* shows everyone online.
- Sign-out keeps all local data. Deleting the Supabase user deletes their cloud rows (cascade).
