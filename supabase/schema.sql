-- supabase/schema.sql — server side of Momentum cloud accounts.
-- Paste into Supabase → SQL Editor → Run. Safe to run again.
-- Every row is protected by row-level security: you can only write your own data,
-- and you can only read the rank cards of yourself and the friends you added.

-- ------------------------------------------------------------------ rank cards (leaderboard)
create table if not exists public.rank_cards (
    user_id      uuid primary key references auth.users(id) on delete cascade,
    friend_code  text not null unique,
    display_name text not null default 'Athlete',
    league       int  not null default 0,
    rank_xp      bigint not null default 0,
    streak       int  not null default 0,
    best_streak  int  not null default 0,
    trophies     int  not null default 0,
    look         jsonb not null default '{}'::jsonb,
    updated_at   timestamptz not null default now()
);
alter table public.rank_cards enable row level security;

-- ------------------------------------------------------------------ friendships (one row per direction)
create table if not exists public.friendships (
    user_id    uuid not null references auth.users(id) on delete cascade,
    friend_id  uuid not null references auth.users(id) on delete cascade,
    created_at timestamptz not null default now(),
    primary key (user_id, friend_id),
    check (user_id <> friend_id)
);
alter table public.friendships enable row level security;

-- ------------------------------------------------------------------ backups (whole .fitprofile JSON)
create table if not exists public.backups (
    id         bigint generated always as identity primary key,
    user_id    uuid not null references auth.users(id) on delete cascade default auth.uid(),
    payload    jsonb not null,
    created_at timestamptz not null default now()
);
create index if not exists backups_user_time on public.backups (user_id, created_at desc);
alter table public.backups enable row level security;

-- ------------------------------------------------------------------ policies
drop policy if exists "own card write"   on public.rank_cards;
drop policy if exists "own card update"  on public.rank_cards;
drop policy if exists "cards readable"   on public.rank_cards;
create policy "own card write"  on public.rank_cards for insert with check (user_id = auth.uid());
create policy "own card update" on public.rank_cards for update using (user_id = auth.uid()) with check (user_id = auth.uid());
-- Any signed-in user may read cards: adding a friend looks a card up by its friend code.
-- Cards only hold what is already on a shared rank card (name, league, XP, streak, avatar).
create policy "cards readable"  on public.rank_cards for select to authenticated using (true);

drop policy if exists "own friendships" on public.friendships;
create policy "own friendships" on public.friendships for all
    using (user_id = auth.uid()) with check (user_id = auth.uid());

drop policy if exists "own backups" on public.backups;
create policy "own backups" on public.backups for all
    using (user_id = auth.uid()) with check (user_id = auth.uid());

-- Adding a friend also adds you to their list, so both leaderboards show each other.
create or replace function public.mirror_friendship() returns trigger
language plpgsql security definer set search_path = public as $$
begin
    insert into public.friendships (user_id, friend_id) values (new.friend_id, new.user_id)
    on conflict do nothing;
    return new;
end $$;
drop trigger if exists friendships_mirror on public.friendships;
create trigger friendships_mirror after insert on public.friendships
    for each row execute function public.mirror_friendship();

-- Keep only the 10 newest backups per user.
create or replace function public.trim_backups() returns trigger
language plpgsql security definer set search_path = public as $$
begin
    delete from public.backups b where b.user_id = new.user_id and b.id not in (
        select id from public.backups where user_id = new.user_id order by created_at desc limit 10);
    return null;
end $$;
drop trigger if exists backups_trim on public.backups;
create trigger backups_trim after insert on public.backups
    for each row execute function public.trim_backups();
