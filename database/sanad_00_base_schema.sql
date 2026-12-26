-- ============================================================================
-- Sanad - STEP 1 of 3: base tables, security (RLS), grants, notification triggers.
-- Run this FIRST in Supabase > SQL Editor, then sanad_pages_8_11.sql, then sanad_signup_trigger.sql.
-- Safe to re-run: everything uses "if not exists" / "or replace" / "drop ... if exists".
-- ============================================================================

-- ---------------------------------------------------------------- profiles (one row per auth user)
create table if not exists public.profiles (
  id uuid primary key references auth.users (id) on delete cascade,
  full_name text, email text, phone text, governorate text, area text, avatar_url text,
  role text not null default 'user' check (role in ('user','admin')),
  is_blocked boolean not null default false,
  created_at timestamptz not null default now(),
  preferred_language text not null default 'en' check (preferred_language in ('ar','en','fr')),
  theme text not null default 'light' check (theme in ('light','dark')),
  email_notifications boolean not null default true,
  app_notifications boolean not null default true
);

-- users that were created before the signup trigger existed
insert into public.profiles (id, email)
select id, email from auth.users on conflict (id) do nothing;

create or replace function public.is_admin() returns boolean language sql stable security definer set search_path = public as $$
  select exists (select 1 from public.profiles where id = auth.uid() and role = 'admin' and not is_blocked)
$$;

-- ---------------------------------------------------------------- donations
create table if not exists public.donations (
  id uuid primary key default gen_random_uuid(),
  donor_id uuid not null references public.profiles (id) on delete cascade,
  title text not null check (char_length(title) between 2 and 100),
  description text check (char_length(description) <= 1000),
  category text not null check (category in ('food','clothes','books','furniture','blankets','appliances','other')),
  quantity int not null default 1 check (quantity between 1 and 10000),
  governorate text, area text, city text, image_url text,
  status text not null default 'pending' check (status in ('pending','available','reserved','completed','rejected','cancelled')),
  expiry_date date,
  created_at timestamptz not null default now()
);
create index if not exists donations_status_created on public.donations (status, created_at desc);
create index if not exists donations_donor on public.donations (donor_id);

-- ---------------------------------------------------------------- requests
create table if not exists public.requests (
  id uuid primary key default gen_random_uuid(),
  donation_id uuid not null references public.donations (id) on delete cascade,
  requester_id uuid not null references public.profiles (id) on delete cascade,
  quantity int not null default 1 check (quantity between 1 and 10000),
  note text check (char_length(note) <= 500),
  status text not null default 'pending' check (status in ('pending','accepted','rejected','cancelled','received','completed')),
  created_at timestamptz not null default now()
);
create index if not exists requests_requester on public.requests (requester_id);
create index if not exists requests_donation on public.requests (donation_id);

-- ---------------------------------------------------------------- notifications
create table if not exists public.notifications (
  id uuid primary key default gen_random_uuid(),
  user_id uuid not null references public.profiles (id) on delete cascade,
  title text not null, message text, type text not null default 'system',
  is_read boolean not null default false,
  created_at timestamptz not null default now()
);
create index if not exists notifications_user on public.notifications (user_id, created_at desc);

-- ---------------------------------------------------------------- Row Level Security
alter table public.profiles enable row level security;
alter table public.donations enable row level security;
alter table public.requests enable row level security;
alter table public.notifications enable row level security;

drop policy if exists profiles_select on public.profiles;
create policy profiles_select on public.profiles for select to authenticated using (id = auth.uid() or public.is_admin());
drop policy if exists profiles_update on public.profiles;
create policy profiles_update on public.profiles for update to authenticated using (id = auth.uid()) with check (id = auth.uid());

drop policy if exists donations_select on public.donations;
create policy donations_select on public.donations for select to authenticated
  using (status in ('available','reserved','completed') or donor_id = auth.uid() or public.is_admin());
drop policy if exists donations_insert on public.donations;
create policy donations_insert on public.donations for insert to authenticated
  with check (donor_id = auth.uid() and status = 'pending'
              and not coalesce((select is_blocked from public.profiles where id = auth.uid()), false));
drop policy if exists donations_update on public.donations;
create policy donations_update on public.donations for update to authenticated using (donor_id = auth.uid()) with check (donor_id = auth.uid());

drop policy if exists requests_select on public.requests;
create policy requests_select on public.requests for select to authenticated
  using (requester_id = auth.uid() or public.is_admin()
         or exists (select 1 from public.donations d where d.id = donation_id and d.donor_id = auth.uid()));
drop policy if exists requests_insert on public.requests;
create policy requests_insert on public.requests for insert to authenticated
  with check (requester_id = auth.uid() and status = 'pending'
              and exists (select 1 from public.donations d where d.id = donation_id and d.status = 'available' and d.donor_id <> auth.uid()));

drop policy if exists notif_own on public.notifications;
create policy notif_own on public.notifications for all to authenticated using (user_id = auth.uid()) with check (user_id = auth.uid());

-- ---------------------------------------------------------------- grants (what the logged-in app user may even attempt)
grant usage on schema public to anon, authenticated;
grant select on public.profiles to authenticated;
grant select, insert on public.donations to authenticated;
grant update (title, description, category, quantity, governorate, area, city, image_url, expiry_date) on public.donations to authenticated;
grant select, insert on public.requests to authenticated;
grant select, delete on public.notifications to authenticated;
grant update (is_read) on public.notifications to authenticated;
-- (status of donations/requests and role/is_blocked of profiles can only change through the SECURITY DEFINER functions)

-- ---------------------------------------------------------------- automatic notifications
create or replace function public.notify_on_request() returns trigger language plpgsql security definer set search_path = public as $$
declare t text; d uuid;
begin
  select title, donor_id into t, d from donations where id = new.donation_id;
  if tg_op = 'INSERT' then
    insert into notifications (user_id, title, message, type) values (d, 'New request', 'Someone requested "' || t || '".', 'request');
  elsif new.status is distinct from old.status then
    insert into notifications (user_id, title, message, type)
    values (new.requester_id, 'Request ' || new.status, 'Your request for "' || t || '" is now ' || new.status || '.',
            case when new.status in ('accepted','received','completed') then 'success'
                 when new.status in ('rejected','cancelled') then 'warning' else 'request' end);
  end if;
  return new;
end $$;
drop trigger if exists trg_notify_request on public.requests;
create trigger trg_notify_request after insert or update of status on public.requests
  for each row execute function public.notify_on_request();

-- ---------------------------------------------------------------- storage bucket for donation photos (used by the Add Donation page later)
insert into storage.buckets (id, name, public) values ('donations', 'donations', true) on conflict (id) do nothing;
drop policy if exists donations_files_write on storage.objects;
create policy donations_files_write on storage.objects for all to authenticated
  using (bucket_id = 'donations' and (storage.foldername(name))[1] = auth.uid()::text)
  with check (bucket_id = 'donations' and (storage.foldername(name))[1] = auth.uid()::text);
